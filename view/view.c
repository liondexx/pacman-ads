/*
 * ============================================================
 *  VIEW — Renderização ANSI nível arcade Nintendo
 * ============================================================
 *  Reescrito do zero para qualidade profissional. Tudo em C
 *  com ANSI puro (sem ncurses, sem dependência externa):
 *
 *  - Paredes com auto-tiling (cantos arredondados, T, blocos)
 *  - Pac-Man com 4 frames de animação e boca direcional
 *  - Fantasmas com indicador de direção, piscar branco no fim
 *  - Power pellet com respiração (radiance pulse)
 *  - Splash arcade com logo gigante e "Pressione ENTER"
 *  - Menu redesenhado com sombra 3D e seletor de mapas
 *  - HUD lateral em estilo arcade cabinet com:
 *      - Gauge gráfico do power-up (barra que diminui)
 *      - Combo grande, cards dos fantasmas com IA
 *      - Estruturas em tempo real (BST/AVL/Graph)
 *      - Barra de progresso de pellets
 *  - Bonus floats (+200, +400...) sobem suavemente
 *  - Animação de morte estendida (9 frames)
 *  - Tela de vitória com flash + benchmark de sorts
 *  - High Scores com pódio para top 3
 * ============================================================
 */

#include "pacman.h"

/* ======================== PLATAFORMA ======================== */

#ifndef _WIN32
static struct termios orig_termios;
static int stdin_pushback = -1;
static int stdin_orig_flags = -1;

static int stdin_read_byte(void)
{
    if (stdin_pushback >= 0)
    {
        int ch = stdin_pushback;
        stdin_pushback = -1;
        return ch;
    }
    unsigned char c;
    ssize_t n = read(STDIN_FILENO, &c, 1);
    if (n == 1)
        return (int)c;
    return -1;
}

static int stdin_peek_byte(void)
{
    if (stdin_pushback >= 0)
        return stdin_pushback;
    unsigned char c;
    ssize_t n = read(STDIN_FILENO, &c, 1);
    if (n == 1)
    {
        stdin_pushback = (int)c;
        return stdin_pushback;
    }
    return -1;
}
#endif

void sleep_ms(int ms)
{
#ifdef _WIN32
    Sleep(ms);
#else
    usleep(ms * 1000);
#endif
}

void enable_ansi(void)
{
#ifdef _WIN32
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    GetConsoleMode(hOut, &mode);
    mode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
    SetConsoleMode(hOut, mode);
    SetConsoleOutputCP(65001);
#endif
}

int kbhit_custom(void)
{
#ifdef _WIN32
    return _kbhit();
#else
    return stdin_peek_byte() >= 0;
#endif
}

int getch_custom(void)
{
#ifdef _WIN32
    return _getch();
#else
    int ch = stdin_read_byte();
    return ch >= 0 ? ch : EOF;
#endif
}

int manhattan(int x1, int y1, int x2, int y2)
{
    return abs(x1 - x2) + abs(y1 - y2);
}

/* ======================== TERMINAL ======================== */

static void move_cursor(int x, int y) { printf("\033[%d;%dH", y + 1, x + 1); }
static void hide_cursor(void) { printf("\033[?25l"); }
static void show_cursor(void) { printf("\033[?25h"); }
static void reset_cursor(void) { printf("\033[H"); }

void view_clear(void) { printf("\033[2J\033[H"); }
void view_flush(void) { fflush(stdout); }

/**
 * view_init — inicializa modo ANSI, desabilita echo do terminal
 * Complexidade: O(1) — operações de terminal fixas
 */
void view_init(void)
{
    enable_ansi();
    setvbuf(stdout, NULL, _IOFBF, 1 << 20);
#ifndef _WIN32
    if (isatty(STDIN_FILENO))
    {
        tcgetattr(STDIN_FILENO, &orig_termios);
        struct termios raw = orig_termios;
        raw.c_iflag &= ~(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
        raw.c_oflag &= ~(OPOST);
        raw.c_lflag &= ~(ECHO | ICANON | IEXTEN);
        raw.c_cc[VMIN] = 0;
        raw.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
        tcflush(STDIN_FILENO, TCIFLUSH);
        stdin_orig_flags = fcntl(STDIN_FILENO, F_GETFL);
        if (stdin_orig_flags >= 0)
            fcntl(STDIN_FILENO, F_SETFL, stdin_orig_flags | O_NONBLOCK);
    }
    setvbuf(stdin, NULL, _IONBF, 0);
    stdin_pushback = -1;
#endif
    hide_cursor();
}

/**
 * view_cleanup — restaura modo original do terminal e mostra cursor
 * Complexidade: O(1) — operações de terminal fixas
 */
void view_cleanup(void)
{
    show_cursor();
    printf(CLR_RESET "\033[49m");
#ifndef _WIN32
    if (isatty(STDIN_FILENO))
    {
        if (stdin_orig_flags >= 0)
            fcntl(STDIN_FILENO, F_SETFL, stdin_orig_flags);
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios);
    }
    stdin_pushback = -1;
#endif
}

/* ======================== PRIMITIVAS ======================== */

static void print_abs(int col, int row, const char *color, const char *str)
{
    move_cursor(col, row);
    printf("%s%s%s", color, str, CLR_RESET);
}

static void clear_rect(int col, int row, int w, int h)
{
    for (int dy = 0; dy < h; dy++)
    {
        move_cursor(col, row + dy);
        for (int dx = 0; dx < w; dx++)
            printf(" ");
    }
}

/* ======================== AUTO-TILING DA PAREDE ======================== */
/*
 * Contorno oco estilo Pac-Man clássico: cada célula de parede desenha
 * apenas as bordas voltadas para corredor (linha simples, não "││"/"──").
 * O miolo dos blocos fica vazio.
 */

static int is_wall_tile(GameModel *m, int x, int y)
{
    if (x < 0 || x >= MAP_W || y < 0 || y >= MAP_H)
        return 1;
    return m->grid[y][x] == TILE_WALL;
}

static const char *wall_glyph(GameModel *m, int x, int y)
{
    int u = is_wall_tile(m, x, y - 1);
    int d = is_wall_tile(m, x, y + 1);
    int l = is_wall_tile(m, x - 1, y);
    int r = is_wall_tile(m, x + 1, y);

    /* Borda voltada para corredor — linha simples (estilo Pac-Man clássico) */
    if (!u)
    {
        if (!l && !r)
            return "──";
        if (!l)
            return "╭─";
        if (!r)
            return "─╮";
        return "──";
    }
    if (!d)
    {
        if (!l && !r)
            return "──";
        if (!l)
            return "╰─";
        if (!r)
            return "─╯";
        return "──";
    }
    if (!l && !r)
        return "│ ";
    if (!l)
        return "│ ";
    if (!r)
        return " │";

    return "  ";
}

/* ======================== CÉLULAS DO MAPA ======================== */

/**
 * view_draw_cell — renderiza uma única célula do mapa com auto-tiling
 * Complexidade: O(1) — operações de saída fixas
 */
void view_draw_cell(GameModel *m, int x, int y)
{
    int tile = m->grid[y][x];
    int sx = OFFSET_X + x * CELL_W;
    int sy = OFFSET_Y + y;
    move_cursor(sx, sy);

    switch (tile)
    {
    case TILE_WALL:
    {
        const char *g = wall_glyph(m, x, y);
        printf("%s%s%s", CLR_WALL, g, CLR_RESET);
        break;
    }
    case TILE_PELLET:
        printf("%s ·%s", CLR_PELLET, CLR_RESET);
        break;
    case TILE_POWER:
    {
        /* Power pellet "respira" em 4 fases visuais */
        int ph = (m->frame_count / 3) % 8;
        const char *glyph;
        const char *color;
        if (ph < 2)
        {
            glyph = " •";
            color = CLR_POWER;
        }
        else if (ph < 4)
        {
            glyph = " ●";
            color = CLR_POWER;
        }
        else if (ph < 6)
        {
            glyph = " ◉";
            color = CLR_ORANGE;
        }
        else
        {
            glyph = " ●";
            color = CLR_POWER;
        }
        printf("%s%s%s", color, glyph, CLR_RESET);
        break;
    }
    case TILE_DOOR:
        printf("%s──%s", CLR_DOOR, CLR_RESET);
        break;
    default:
        printf("  ");
        break;
    }
}

/**
 * view_draw_map — renderiza toda a grade do labirinto
 * Complexidade: O(MAP_W × MAP_H) = O(868) ≈ O(1) constante
 */
void view_draw_map(GameModel *m)
{
    for (int y = 0; y < MAP_H; y++)
        for (int x = 0; x < MAP_W; x++)
            view_draw_cell(m, x, y);

    /* Moldura externa — linha simples (mesma espessura das paredes internas) */
    int left = OFFSET_X - 2;
    int top = OFFSET_Y - 1;
    int right = OFFSET_X + MAP_W * CELL_W;
    int bottom = OFFSET_Y + MAP_H;

    move_cursor(left, top);
    printf("%s┌", CLR_WALL);
    for (int i = 0; i < MAP_W * CELL_W + 2; i++)
        printf("─");
    printf("┐%s", CLR_RESET);

    for (int row = top + 1; row < bottom + 1; row++)
    {
        move_cursor(left, row);
        printf("%s│%s", CLR_WALL, CLR_RESET);
        move_cursor(right + 1, row);
        printf("%s│%s", CLR_WALL, CLR_RESET);
    }

    move_cursor(left, bottom + 1);
    printf("%s└", CLR_WALL);
    for (int i = 0; i < MAP_W * CELL_W + 2; i++)
        printf("─");
    printf("┘%s", CLR_RESET);
}

/* ======================== ENTIDADES — PAC-MAN ======================== */

static const char *pacman_sprite(GameModel *m)
{
    int anim = (m->frame_count / 3) % 4;
    int dx = m->current_dx, dy = m->current_dy;
    if (dx == 0 && dy == 0)
        dx = 1; /* parado: olha p/ direita */

    if (anim == 0)
        return "● ";

    if (anim == 1 || anim == 3)
    {
        if (dx > 0)
            return "ᗧ ";
        if (dx < 0)
            return " ᗤ";
        if (dy < 0)
            return "ᗢ ";
        return "ᗣ ";
    }

    if (dx > 0)
        return "ᗧ ";
    if (dx < 0)
        return " ᗤ";
    if (dy < 0)
        return "ᗢ ";
    return "ᗣ ";
}

/* ======================== ENTIDADES — FANTASMAS ======================== */

static const char *ghost_sprite(Ghost *g, int frame)
{
    if (g->vulnerable)
    {
        return (frame % 6 < 3) ? "ᗣ▒" : "◌◌";
    }
    if (g->e.dx > 0)
        return "ᗣ›";
    if (g->e.dx < 0)
        return "‹ᗣ";
    if (g->e.dy < 0)
        return "ᗣˆ";
    if (g->e.dy > 0)
        return "ᗣˇ";
    return "ᗣ ";
}

static const char *ghost_color(int i, Ghost *g, int frame)
{
    if (g->vulnerable)
    {
        return (frame % 8 < 4) ? CLR_VULN : CLR_VULN2;
    }
    switch (i)
    {
    case 0:
        return CLR_BLINKY;
    case 1:
        return CLR_PINKY;
    case 2:
        return CLR_INKY;
    case 3:
        return CLR_CLYDE;
    }
    return CLR_RESET;
}

/**
 * view_draw_entities — renderiza Pac-Man e 4 fantasmas
 * Complexidade: O(GHOSTS) = O(1) — apenas 5 entidades
 */
void view_draw_entities(GameModel *m)
{
    for (int i = 0; i < GHOSTS; i++)
    {
        if (m->ghosts[i].in_house && m->ghosts[i].release_timer > 0)
            continue;
        Ghost *g = &m->ghosts[i];
        move_cursor(OFFSET_X + g->e.x * CELL_W, OFFSET_Y + g->e.y);
        printf("%s%s%s", ghost_color(i, g, m->frame_count),
               ghost_sprite(g, m->frame_count), CLR_RESET);
    }
    move_cursor(OFFSET_X + m->pacman.x * CELL_W, OFFSET_Y + m->pacman.y);
    printf("%s%s%s", CLR_PACMAN, pacman_sprite(m), CLR_RESET);
}

void view_erase_entities(GameModel *m)
{
    view_draw_cell(m, m->pacman.x, m->pacman.y);
    for (int i = 0; i < GHOSTS; i++)
    {
        if (m->ghosts[i].in_house && m->ghosts[i].release_timer > 0)
            continue;
        view_draw_cell(m, m->ghosts[i].e.x, m->ghosts[i].e.y);
    }
}

/* ======================== HEADER SUPERIOR ======================== */

static void view_draw_header(GameModel *m)
{
    int center = OFFSET_X + MAP_W * CELL_W / 2;

    /* 1UP */
    move_cursor(OFFSET_X, 1);
    printf("%s 1UP %s", CLR_DIM, CLR_RESET);
    move_cursor(OFFSET_X + 1, 2);
    printf("%s%6d%s", CLR_SCORE, m->score, CLR_RESET);

    /* HIGH SCORE central */
    move_cursor(center - 6, 1);
    printf("%sHIGH SCORE%s", CLR_DIM, CLR_RESET);
    move_cursor(center - 3, 2);
    printf("%s%6d%s", CLR_TITLE, m->high_score, CLR_RESET);

    /* NIVEL à direita */
    int right = OFFSET_X + MAP_W * CELL_W - 8;
    move_cursor(right, 1);
    printf("%sNIVEL%s", CLR_DIM, CLR_RESET);
    move_cursor(right + 1, 2);
    printf("%s  %02d %s", CLR_CYAN, m->level, CLR_RESET);

    /* Separador fino */
    move_cursor(OFFSET_X - 2, 3);
    printf("%s", CLR_DIM2);
    for (int i = 0; i < MAP_W * CELL_W + 4; i++)
        printf("─");
    printf("%s", CLR_RESET);

    /* Linha de vidas + badge auto-play */
    move_cursor(OFFSET_X, 4);
    for (int i = 0; i < MAP_W * CELL_W; i++)
        printf(" ");
    move_cursor(OFFSET_X, 4);
    printf("%sVIDAS%s ", CLR_DIM, CLR_RESET);
    for (int i = 0; i < m->lives - 1 && i < 5; i++)
        printf("%sᗧ %s", CLR_PACMAN, CLR_RESET);

    if (m->auto_play)
    {
        move_cursor(center - 7, 4);
        int blink = (m->frame_count / 8) % 2;
        if (blink)
            printf("%s ▶ AUTO-PLAY ◀ %s", CLR_AUTO_TAG, CLR_RESET);
        else
            printf("%s   AUTO-PLAY   %s", CLR_GREEN, CLR_RESET);
    }
}

/* ======================== PAINEL LATERAL (arcade cabinet) ======================== */

#define PANEL_X (OFFSET_X + MAP_W * CELL_W + 4)
#define PANEL_W 22

static void panel_top(int row)
{
    move_cursor(PANEL_X, row);
    printf("%s╭", CLR_PANEL_BORDER);
    for (int i = 0; i < PANEL_W - 2; i++)
        printf("─");
    printf("╮%s", CLR_RESET);
}

static void panel_bottom(int row)
{
    move_cursor(PANEL_X, row);
    printf("%s╰", CLR_PANEL_BORDER);
    for (int i = 0; i < PANEL_W - 2; i++)
        printf("─");
    printf("╯%s", CLR_RESET);
}

static void panel_sep(int row)
{
    move_cursor(PANEL_X, row);
    printf("%s├", CLR_PANEL_BORDER);
    for (int i = 0; i < PANEL_W - 2; i++)
        printf("─");
    printf("┤%s", CLR_RESET);
}

static void panel_text(int row, const char *color, const char *text)
{
    move_cursor(PANEL_X, row);
    printf("%s│%s", CLR_PANEL_BORDER, CLR_RESET);
    move_cursor(PANEL_X + 1, row);
    printf("                    "); /* limpa */
    move_cursor(PANEL_X + 2, row);
    printf("%s%s%s", color, text, CLR_RESET);
    move_cursor(PANEL_X + PANEL_W - 1, row);
    printf("%s│%s", CLR_PANEL_BORDER, CLR_RESET);
}

static void panel_header(int row, const char *text)
{
    move_cursor(PANEL_X, row);
    printf("%s│%s", CLR_PANEL_BORDER, CLR_RESET);
    move_cursor(PANEL_X + 1, row);
    printf("%s%s", CLR_SEL_BG, CLR_PANEL_HDR);
    int len = (int)strlen(text);
    int pad = (PANEL_W - 2 - len) / 2;
    if (pad < 0)
        pad = 0;
    for (int i = 0; i < pad; i++)
        printf(" ");
    printf("%s", text);
    int rem = PANEL_W - 2 - pad - len;
    if (rem < 0)
        rem = 0;
    for (int i = 0; i < rem; i++)
        printf(" ");
    printf("%s", CLR_RESET);
    move_cursor(PANEL_X + PANEL_W - 1, row);
    printf("%s│%s", CLR_PANEL_BORDER, CLR_RESET);
}

/* Gauge horizontal (barra que vai diminuindo) */
static void panel_gauge(int row, const char *label, int value, int max, const char *color)
{
    move_cursor(PANEL_X, row);
    printf("%s│%s ", CLR_PANEL_BORDER, CLR_RESET);
    printf("%s%-5s%s ", CLR_DIM, label, CLR_RESET);

    int bar_w = PANEL_W - 10;
    int filled = (max > 0) ? (value * bar_w) / max : 0;
    if (filled < 0)
        filled = 0;
    if (filled > bar_w)
        filled = bar_w;

    printf("%s", color);
    for (int i = 0; i < filled; i++)
        printf("█");
    printf("%s", CLR_DIM2);
    for (int i = filled; i < bar_w; i++)
        printf("░");
    printf("%s ", CLR_RESET);

    move_cursor(PANEL_X + PANEL_W - 1, row);
    printf("%s│%s", CLR_PANEL_BORDER, CLR_RESET);
}

/* Card de fantasma: cor + sprite + nome + algoritmo */
static void panel_ghost_card(int row, const char *clr, const char *name, const char *ai)
{
    move_cursor(PANEL_X, row);
    printf("%s│%s ", CLR_PANEL_BORDER, CLR_RESET);
    printf("%sᗣ%s %s%-7s%s %s%-8s%s",
           clr, CLR_RESET,
           clr, name, CLR_RESET,
           CLR_DIM, ai, CLR_RESET);
    move_cursor(PANEL_X + PANEL_W - 1, row);
    printf("%s│%s", CLR_PANEL_BORDER, CLR_RESET);
}

void view_draw_side_panel(GameModel *m)
{
    int r = OFFSET_Y - 1;

    panel_top(r++);
    panel_header(r++, "PAC-MAN  ARCADE");
    panel_sep(r++);

    /* ---- Power gauge ---- */
    panel_header(r++, "POWER");
    if (m->power_timer > 0)
    {
        char buf[48];
        snprintf(buf, sizeof(buf), "%2ds restante", m->power_timer / 12);
        panel_text(r++, CLR_POWER, buf);
        panel_gauge(r++, "GAUGE", m->power_timer, POWER_TIME, CLR_POWER);
    }
    else
    {
        panel_text(r++, CLR_DIM, "inativo");
        panel_gauge(r++, "GAUGE", 0, POWER_TIME, CLR_POWER);
    }
    panel_sep(r++);

    /* ---- Combo grande ---- */
    {
        panel_header(r++, "COMBO");
        char buf[48];
        if (m->ghost_eat_combo > 0)
            snprintf(buf, sizeof(buf), " x%d  +%d pts",
                     m->ghost_eat_combo, 200 << (m->ghost_eat_combo - 1));
        else
            snprintf(buf, sizeof(buf), " x0  (sem combo)");
        panel_text(r++, m->ghost_eat_combo > 0 ? CLR_ORANGE : CLR_DIM, buf);
    }
    panel_sep(r++);

    /* ---- Cards dos fantasmas ---- */
    panel_header(r++, "FANTASMAS / IA");
    panel_ghost_card(r++, CLR_BLINKY, "Blinky", "Dijkstra");
    panel_ghost_card(r++, CLR_PINKY, "Pinky", "BFS");
    panel_ghost_card(r++, CLR_INKY, "Inky", "DFS");
    panel_ghost_card(r++, CLR_CLYDE, "Clyde", "Manhatt.");
    panel_sep(r++);

    /* ---- Estruturas ---- */
    panel_header(r++, "ESTRUTURAS");
    {
        char buf[64];
        /* RF03: exibe h, n, min, max da BST */
        BSTNode *bmin = bst_min(m->score_tree);
        BSTNode *bmax = bst_max(m->score_tree);
        snprintf(buf, sizeof(buf), "BST h=%-2d n=%-2d",
                 bst_height(m->score_tree), bst_count(m->score_tree));
        panel_text(r++, CLR_CYAN, buf);
        snprintf(buf, sizeof(buf), "    mn=%-5d mx=%-5d",
                 bmin ? bmin->score : 0, bmax ? bmax->score : 0);
        panel_text(r++, CLR_DIM, buf);

        /* M03/M05: exibe h, fator de balanço e contadores de rotação AVL */
        int avl_rs, avl_rd;
        avl_get_rotation_counts(&avl_rs, &avl_rd);
        snprintf(buf, sizeof(buf), "AVL h=%-2d b=%-2d",
                 avl_height(m->powerup_tree), avl_balance_factor(m->powerup_tree));
        panel_text(r++, CLR_CYAN, buf);
        snprintf(buf, sizeof(buf), "    rs=%-3d rd=%-3d", avl_rs, avl_rd); /* M05 */
        panel_text(r++, CLR_DIM, buf);

        int edges = 0;
        if (m->maze_graph)
        {
            for (int i = 0; i < m->maze_graph->num_vertices; i++)
            {
                AdjNode *cur = m->maze_graph->adj_list[i];
                while (cur)
                {
                    edges++;
                    cur = cur->next;
                }
            }
        }
        snprintf(buf, sizeof(buf), "Graph E=%-4d", edges); /* RF05 */
        panel_text(r++, CLR_CYAN, buf);
    }
    panel_sep(r++);

    /* ---- DOTS ---- */
    panel_header(r++, "DOTS");
    panel_gauge(r++, "MAP",
                m->total_pellets - m->pellets_left,
                m->total_pellets > 0 ? m->total_pellets : 1,
                CLR_PELLET);
    {
        char buf[48];
        snprintf(buf, sizeof(buf), "restam: %d", m->pellets_left);
        panel_text(r++, CLR_PELLET, buf);
    }
    panel_sep(r++);

    /* ---- Auto-play stats ---- */
    if (m->auto_play)
    {
        panel_header(r++, "AUTO-PLAY");
        char buf[48];
        snprintf(buf, sizeof(buf), "pellets:  %3d", m->auto_pellets_eaten);
        panel_text(r++, CLR_AUTO_TAG, buf);
        snprintf(buf, sizeof(buf), "ghosts :  %3d", m->auto_ghosts_eaten);
        panel_text(r++, CLR_AUTO_TAG, buf);
        char st[16];
        strncpy(st, m->auto_status, 14);
        st[14] = '\0';
        snprintf(buf, sizeof(buf), "modo: %s", st);
        panel_text(r++, CLR_GREEN, buf);
        panel_sep(r++);
    }

    /* ---- Atalhos ---- */
    panel_header(r++, "CONTROLES");
    panel_text(r++, CLR_DIM, "WASD/setas mover");
    panel_text(r++, CLR_DIM, "P  pausar");
    panel_text(r++, CLR_DIM, "Q  sair");

    panel_bottom(r);
}

void view_draw_hud(GameModel *m)
{
    view_draw_header(m);
    view_draw_side_panel(m);
}

/* ======================== MENSAGENS NO MAPA ======================== */

void view_draw_ready(void)
{
    int col = OFFSET_X + (MAP_W * CELL_W / 2) - 6;
    int row = OFFSET_Y + 17;
    move_cursor(col, row);
    printf("%s┌────────────┐%s", CLR_READY, CLR_RESET);
    move_cursor(col, row + 1);
    printf("%s│   READY!   │%s", CLR_READY, CLR_RESET);
    move_cursor(col, row + 2);
    printf("%s└────────────┘%s", CLR_READY, CLR_RESET);
}

void view_clear_ready(GameModel *m)
{
    int col = OFFSET_X + (MAP_W * CELL_W / 2) - 6;
    int row = OFFSET_Y + 17;
    const int box_w = 14;

    for (int dy = 0; dy < 3; dy++)
    {
        move_cursor(col, row + dy);
        for (int i = 0; i < box_w; i++)
            printf(" ");
    }

    int x0 = (col - OFFSET_X) / CELL_W;
    int x1 = (col - OFFSET_X + box_w - 1) / CELL_W;
    int y0 = row - OFFSET_Y;
    int y1 = row - OFFSET_Y + 2;
    for (int y = y0; y <= y1 && y < MAP_H; y++)
        for (int x = x0; x <= x1 && x < MAP_W; x++)
            view_draw_cell(m, x, y);
    view_draw_entities(m);
}

/* ======================== ANIMAÇÃO DE MORTE ======================== */

void view_draw_death_anim(GameModel *m, int frame)
{
    const char *frames[] = {
        "ᗧ ", "◔ ", "◑ ", "◕ ", "● ", "◉ ", "○ ", "· ", "  "};
    int idx = frame / 2;
    if (idx >= 9)
        idx = 8;
    const char *colors[] = {
        CLR_PACMAN, CLR_PACMAN, CLR_PACMAN_SHADOW, CLR_ORANGE,
        CLR_ORANGE, CLR_GAMEOVER, CLR_GAMEOVER, CLR_DIM, CLR_DIM};
    move_cursor(OFFSET_X + m->pacman.x * CELL_W, OFFSET_Y + m->pacman.y);
    printf("%s%s%s", colors[idx], frames[idx], CLR_RESET);
}

/* ======================== BONUS FLOATS ======================== */

void view_draw_bonus(GameModel *m)
{
    if (m->bonus_timer <= 0 || m->bonus_points <= 0)
        return;
    int sx = OFFSET_X + m->bonus_x * CELL_W;
    int sy = OFFSET_Y + m->bonus_y - (6 - m->bonus_timer) / 2;
    if (sy < OFFSET_Y)
        sy = OFFSET_Y;
    move_cursor(sx, sy);
    const char *col = (m->bonus_points >= 800) ? CLR_TITLE : (m->bonus_points >= 400) ? CLR_ORANGE
                                                         : (m->bonus_points >= 200)   ? CLR_CYAN
                                                                                      : CLR_GREEN;
    printf("%s+%d%s", col, m->bonus_points, CLR_RESET);
}

/**
 * view_draw_game — renderiza frame completo (mapa + entities + HUD)
 * Complexidade: O(MAP_W × MAP_H) — dominado por view_draw_map
 */
void view_draw_game(GameModel *m)
{
    reset_cursor();
    view_draw_map(m);
    view_draw_hud(m);
    view_draw_entities(m);
    view_flush();
}

/* ======================== CAIXAS DECORATIVAS ======================== */

static void draw_box_double(int col, int row, int w, int h, const char *color)
{
    move_cursor(col, row);
    printf("%s╔", color);
    for (int i = 0; i < w - 2; i++)
        printf("═");
    printf("╗%s", CLR_RESET);

    for (int r = row + 1; r < row + h - 1; r++)
    {
        move_cursor(col, r);
        printf("%s║%s", color, CLR_RESET);
        move_cursor(col + w - 1, r);
        printf("%s║%s", color, CLR_RESET);
    }

    move_cursor(col, row + h - 1);
    printf("%s╚", color);
    for (int i = 0; i < w - 2; i++)
        printf("═");
    printf("╝%s", CLR_RESET);
}

static void draw_box_round(int col, int row, int w, int h, const char *color)
{
    move_cursor(col, row);
    printf("%s╭", color);
    for (int i = 0; i < w - 2; i++)
        printf("─");
    printf("╮%s", CLR_RESET);

    for (int r = row + 1; r < row + h - 1; r++)
    {
        move_cursor(col, r);
        printf("%s│%s", color, CLR_RESET);
        move_cursor(col + w - 1, r);
        printf("%s│%s", color, CLR_RESET);
    }

    move_cursor(col, row + h - 1);
    printf("%s╰", color);
    for (int i = 0; i < w - 2; i++)
        printf("─");
    printf("╯%s", CLR_RESET);
}

/* Caixa com sombra (efeito 3D) — usada em menu/splash/scores/help */
static void draw_box_shadow(int col, int row, int w, int h)
{
    /* Sombra abaixo/direita */
    for (int r = row + 1; r < row + h; r++)
    {
        move_cursor(col + w, r);
        printf("%s ▓%s", CLR_DIM2, CLR_RESET);
    }
    move_cursor(col + 1, row + h);
    printf("%s", CLR_DIM2);
    for (int i = 0; i < w + 1; i++)
        printf("▓");
    printf("%s", CLR_RESET);

    draw_box_double(col, row, w, h, CLR_WALL_HI);
    if (w >= 6 && h >= 6)
        draw_box_round(col + 1, row + 1, w - 2, h - 2, CLR_PANEL_BORDER);
}

static void draw_divider(int col, int row, int w)
{
    move_cursor(col, row);
    printf("%s╠", CLR_WALL_HI);
    for (int i = 0; i < w - 2; i++)
        printf("═");
    printf("╣%s", CLR_RESET);
}

/* ======================== SPLASH ARCADE ======================== */
/*
 * Tela inicial estilo arcade clássico: logo gigante, tabela de
 * pontos, atract-mode (Pac-Man fugindo dos fantasmas) e
 * "PRESSIONE ENTER" piscando. Qualquer tecla avança ao menu.
 */
void view_draw_splash(GameModel *m)
{
    static int drawn = 0;

    if (!drawn)
    {
        view_clear();
        drawn = 1;
        reset_cursor();
    }

    int W = 74, H = 28;
    int bx = 4, by = 1;

    if (!drawn)
    {
        draw_box_shadow(bx, by, W, H);

        /* Logo centralizado */
        int cy = by + 3;
        int logo_x = bx + (W - 60) / 2;
        print_abs(logo_x, cy, CLR_TITLE, "██████╗  █████╗  ██████╗      ███╗   ███╗ █████╗ ███╗   ██╗");
        print_abs(logo_x, cy + 1, CLR_TITLE, "██╔══██╗██╔══██╗██╔════╝      ████╗ ████║██╔══██╗████╗  ██║");
        print_abs(logo_x, cy + 2, CLR_TITLE_ALT, "██████╔╝███████║██║           ██╔████╔██║███████║██╔██╗ ██║");
        print_abs(logo_x, cy + 3, CLR_TITLE_ALT, "██╔═══╝ ██╔══██║██║           ██║╚██╔╝██║██╔══██║██║╚██╗██║");
        print_abs(logo_x, cy + 4, CLR_TITLE, "██║     ██║  ██║╚██████╗      ██║ ╚═╝ ██║██║  ██║██║ ╚████║");
        print_abs(logo_x, cy + 5, CLR_TITLE, "╚═╝     ╚═╝  ╚═╝ ╚═════╝      ╚═╝     ╚═╝╚═╝  ╚═╝╚═╝  ╚═══╝");

        /* Subtítulo */
        {
            const char *sub1 = "CONSOLE  EDITION   ·   ARCADE  CLASSIC";
            const char *sub2 = "UniCesumar  ·  Estruturas de Dados";
            print_abs(bx + (W - 38) / 2, cy + 7, CLR_SUBTITLE, sub1);
            print_abs(bx + (W - 34) / 2, cy + 8, CLR_DIM, sub2);
        }

        /* Tabela de pontuação */
        int sy = by + 15;
        print_abs(bx + (W - 46) / 2, sy, CLR_DIM,
                  "─────────────  PONTUAÇÃO  ─────────────");

        int px = bx + 8;
        print_abs(px, sy + 1, CLR_PELLET, "·");
        print_abs(px + 3, sy + 1, CLR_DIM, "10 PTS");
        print_abs(px, sy + 2, CLR_POWER, "●");
        print_abs(px + 3, sy + 2, CLR_DIM, "50 PTS");

        print_abs(px + 18, sy + 1, CLR_BLINKY, "ᗣ");
        print_abs(px + 21, sy + 1, CLR_DIM, "200 PTS");
        print_abs(px + 18, sy + 2, CLR_PINKY, "ᗣ");
        print_abs(px + 21, sy + 2, CLR_DIM, "400 PTS");

        print_abs(px + 38, sy + 1, CLR_INKY, "ᗣ");
        print_abs(px + 41, sy + 1, CLR_DIM, "800 PTS");
        print_abs(px + 38, sy + 2, CLR_CLYDE, "ᗣ");
        print_abs(px + 41, sy + 2, CLR_DIM, "1600 PTS");
    }

    /* Atract mode: Pac-Man perseguido por fantasmas */
    int aw = W - 12;
    int total = aw + 12;
    int t = m->frame_count % total;
    int ay = by + H - 5;

    move_cursor(bx + 4, ay);
    for (int i = 0; i < W - 8; i++)
        printf(" ");

    int pac_x = bx + 4 + t;
    int blinky = bx + 4 + t - 3;
    int pinky = bx + 4 + t - 5;
    int inky = bx + 4 + t - 7;
    int clyde = bx + 4 + t - 9;

    int pellet_x = bx + 4 + ((t + aw / 2) % total);
    if (pellet_x < bx + W - 4 && pellet_x > bx + 4)
    {
        move_cursor(pellet_x, ay);
        printf("%s ●%s", CLR_POWER, CLR_RESET);
    }

    if (clyde > bx + 4 && clyde < bx + W - 4)
    {
        move_cursor(clyde, ay);
        printf("%sᗣ %s", CLR_CLYDE, CLR_RESET);
    }
    if (inky > bx + 4 && inky < bx + W - 4)
    {
        move_cursor(inky, ay);
        printf("%sᗣ %s", CLR_INKY, CLR_RESET);
    }
    if (pinky > bx + 4 && pinky < bx + W - 4)
    {
        move_cursor(pinky, ay);
        printf("%sᗣ %s", CLR_PINKY, CLR_RESET);
    }
    if (blinky > bx + 4 && blinky < bx + W - 4)
    {
        move_cursor(blinky, ay);
        printf("%sᗣ %s", CLR_BLINKY, CLR_RESET);
    }
    if (pac_x > bx + 4 && pac_x < bx + W - 4)
    {
        const char *sp = ((m->frame_count / 3) % 2) ? "ᗧ " : "● ";
        move_cursor(pac_x, ay);
        printf("%s%s%s", CLR_PACMAN, sp, CLR_RESET);
    }

    /* "PRESSIONE ENTER" piscando */
    int blink = (m->frame_count / 10) % 2;
    int press_y = by + H - 3;
    move_cursor(bx + 4, press_y);
    for (int i = 0; i < W - 8; i++)
        printf(" ");
    if (blink)
    {
        const char *msg = "▶  PRESSIONE  ENTER  PARA  COMECAR  ◀";
        move_cursor(bx + (W - 37) / 2, press_y);
        printf("%s%s%s", CLR_TITLE, msg, CLR_RESET);
    }

    view_flush();
    m->frame_count++;
}

/* ======================== MENU PRINCIPAL (com seletor de mapas) ======================== */

static void menu_item_styled(int x, int y, int selected, const char *text, const char *hotkey, int width)
{
    move_cursor(x, y);
    if (selected)
    {
        printf("%s%s ▶ %s%-*s   %s%s%s",
               CLR_SEL_BG, CLR_TITLE,
               CLR_TITLE, width, text,
               CLR_DIM, hotkey ? hotkey : "",
               CLR_RESET);
    }
    else
    {
        printf("   %s%-*s%s   %s%s%s",
               CLR_SUBTITLE, width, text, CLR_RESET,
               CLR_DIM2, hotkey ? hotkey : "",
               CLR_RESET);
    }
}

void view_draw_menu(GameModel *m)
{
    static int drawn = 0;
    static int last_sel = -1;
    static int last_map = -1;
    static int last_blink = -1;
    static int last_anim = -1;

    int bx = 3, by = 1;
    int bw = 78, bh = 38;

    if (!drawn)
    {
        view_clear();
        draw_box_shadow(bx, by, bw, bh);
    }

    /* ── Logo PAC-MAN gigante (centralizado) ── */
    int cy = by + 2;
    int logo_x = bx + (bw - 60) / 2;
    if (!drawn)
    {
        print_abs(logo_x, cy, CLR_TITLE, "██████╗  █████╗  ██████╗      ███╗   ███╗ █████╗ ███╗   ██╗");
        print_abs(logo_x, cy + 1, CLR_TITLE, "██╔══██╗██╔══██╗██╔════╝      ████╗ ████║██╔══██╗████╗  ██║");
        print_abs(logo_x, cy + 2, CLR_TITLE_ALT, "██████╔╝███████║██║           ██╔████╔██║███████║██╔██╗ ██║");
        print_abs(logo_x, cy + 3, CLR_TITLE_ALT, "██╔═══╝ ██╔══██║██║           ██║╚██╔╝██║██╔══██║██║╚██╗██║");
        print_abs(logo_x, cy + 4, CLR_TITLE, "██║     ██║  ██║╚██████╗      ██║ ╚═╝ ██║██║  ██║██║ ╚████║");
        print_abs(logo_x, cy + 5, CLR_TITLE, "╚═╝     ╚═╝  ╚═╝ ╚═════╝      ╚═╝     ╚═╝╚═╝  ╚═╝╚═╝  ╚═══╝");
    }

    /* Sub título + HI-SCORE */
    cy += 7;
    if (!drawn)
    {
        const char *sub = "Console Edition · Estruturas de Dados · UniCesumar";
        int slen = (int)strlen(sub) - 4; /* compensar UTF-8 do · */
        print_abs(bx + (bw - slen) / 2, cy, CLR_DIM, sub);
    }

    /* Atract animado (Pac-Man + ghosts) */
    cy += 2;
    {
        int ax = bx + 6;
        int ay = cy;
        int w = bw - 12;
        int total = w + 10;
        int t = (m->frame_count / 2) % total;

        if (t != last_anim || !drawn)
        {
            last_anim = t;
            move_cursor(ax, ay);
            for (int i = 0; i < w; i++)
                printf(" ");

            int pellet_x = ax + ((t + w / 2) % total);
            if (pellet_x < ax + w - 1 && pellet_x > ax)
            {
                move_cursor(pellet_x, ay);
                printf("%s ●%s", CLR_POWER, CLR_RESET);
            }

            int pac = ax + t;
            int b = ax + t - 3;
            int p = ax + t - 5;
            int in = ax + t - 7;
            int c = ax + t - 9;

            if (c > ax && c < ax + w - 1)
            {
                move_cursor(c, ay);
                printf("%sᗣ %s", CLR_CLYDE, CLR_RESET);
            }
            if (in > ax && in < ax + w - 1)
            {
                move_cursor(in, ay);
                printf("%sᗣ %s", CLR_INKY, CLR_RESET);
            }
            if (p > ax && p < ax + w - 1)
            {
                move_cursor(p, ay);
                printf("%sᗣ %s", CLR_PINKY, CLR_RESET);
            }
            if (b > ax && b < ax + w - 1)
            {
                move_cursor(b, ay);
                printf("%sᗣ %s", CLR_BLINKY, CLR_RESET);
            }
            if (pac > ax && pac < ax + w - 1)
            {
                const char *sp = ((m->frame_count / 3) % 2) ? "ᗧ " : "● ";
                move_cursor(pac, ay);
                printf("%s%s%s", CLR_PACMAN, sp, CLR_RESET);
            }
        }
    }

    /* Divisor */
    cy += 2;
    if (!drawn)
        draw_divider(bx, cy, bw);

    /* ── SELETOR DE MAPA + PREVIEW (lado a lado) ── */
    cy += 2;
    const char *maps[MAP_COUNT] = {"Classico", "Arena aberta", "Labirinto duro"};
    const char *descs[MAP_COUNT] = {
        "Equilibrado, fiel ao layout original.",
        "Mais espaco aberto pra correr e reagir.",
        "Mais paredes, curvas e risco. Avancado."};
    /* Mini-previews ASCII (4 linhas x ~17 chars) */
    const char *preview[MAP_COUNT][4] = {
        {"#######  ########",
         "#.....#  #.....#",
         "#.###.####.###.#",
         "#######  ########"},
        {"#...............#",
         "#  o  . .  o    #",
         "#... + + + +  ..#",
         "#...............#"},
        {"#####  ##  ## ###",
         "#...#  ..  #..  #",
         "###.#  ##  #.####",
         "#...#  ##     ..#"}};

    if (!drawn)
        print_abs(bx + 4, cy, CLR_GREEN, "▼ MAPA");
    if (!drawn)
        print_abs(bx + bw / 2 + 4, cy, CLR_GREEN, "▼ PREVIEW");

    /* Esquerda: seleção do mapa, sempre redesenha quando muda */
    if (!drawn || m->map_selected != last_map)
    {
        last_map = m->map_selected;
        clear_rect(bx + 4, cy + 1, bw / 2 - 8, 6);
        move_cursor(bx + 4, cy + 1);
        printf("%s◀%s  %s%-14s%s  %s▶%s",
               CLR_CYAN, CLR_RESET,
               CLR_TITLE, maps[m->map_selected], CLR_RESET,
               CLR_CYAN, CLR_RESET);
        move_cursor(bx + 4, cy + 3);
        printf("%s%s%s", CLR_SUBTITLE, descs[m->map_selected], CLR_RESET);
        move_cursor(bx + 4, cy + 5);
        printf("%s← → ou M para trocar%s", CLR_DIM, CLR_RESET);

        /* Preview na metade direita: 4 linhas de 16 chars usando # e . */
        clear_rect(bx + bw / 2 + 4, cy + 1, 20, 5);
        for (int i = 0; i < 4; i++)
        {
            move_cursor(bx + bw / 2 + 4, cy + 1 + i);
            const char *line = preview[m->map_selected][i];
            for (const char *p = line; *p; p++)
            {
                char c = *p;
                if (c == '#')
                {
                    printf("%s█%s", CLR_WALL, CLR_RESET);
                }
                else if (c == '.')
                {
                    printf("%s·%s", CLR_PELLET, CLR_RESET);
                }
                else if (c == 'o' || c == '+' || c == '*')
                {
                    printf("%s●%s", CLR_POWER, CLR_RESET);
                }
                else if (c == '-')
                {
                    printf("%s═%s", CLR_DOOR, CLR_RESET);
                }
                else
                {
                    putchar(' ');
                }
            }
        }
    }

    /* Divisor antes do menu */
    cy += 7;
    if (!drawn)
        draw_divider(bx, cy, bw);

    /* ── Menu de opções ── */
    cy += 2;
    if (!drawn || m->menu_selected != last_sel)
    {
        last_sel = m->menu_selected;
        int mx = bx + 18;
        menu_item_styled(mx, cy + 0, m->menu_selected == 0, "Jogar  (Manual)", "[ENTER]", 30);
        menu_item_styled(mx, cy + 1, m->menu_selected == 1, "Jogar Sozinho (Auto-Play)", "[A]    ", 30);
        menu_item_styled(mx, cy + 2, m->menu_selected == 2, "Modo Explicacao", "[E]    ", 30);
        menu_item_styled(mx, cy + 3, m->menu_selected == 3, "High Scores", "[H]    ", 30);
        menu_item_styled(mx, cy + 4, m->menu_selected == 4, "Sair", "[Q]    ", 30);
    }

    cy += 7;
    {
        int blink = (m->frame_count / 12) % 2;
        if (!drawn || blink != last_blink)
        {
            last_blink = blink;
            move_cursor(bx + 4, cy);
            for (int i = 0; i < bw - 8; i++)
                printf(" ");
            if (blink == 0)
            {
                const char *msg = "▲ ▼  navegar  ·  ENTER  selecionar  ·  ◀ ▶  trocar mapa";
                print_abs(bx + (bw - 56) / 2, cy, CLR_SUBTITLE, msg);
            }
        }
    }

    /* Rodapé arcade */
    {
        const char *foot = " INSERT COIN  ·  CREDITS 99  ·  © 2026 ";
        int flen = 38;
        move_cursor(bx + (bw - flen) / 2, by + bh - 3);
        printf("%s%s%s", CLR_DIM, foot, CLR_RESET);
    }

    view_flush();
    m->frame_count++;
    drawn = 1;
}

/* ======================== GAME OVER ======================== */

void view_draw_gameover(GameModel *m)
{
    view_clear();

    int W = 50, H = 13;
    int cx = OFFSET_X + (MAP_W * CELL_W - W) / 2;
    int cy = OFFSET_Y + (MAP_H - H) / 2;

    draw_box_shadow(cx, cy, W, H);

    int tx = cx + 6;
    int ty = cy + 2;
    print_abs(tx + 0, ty, CLR_GAMEOVER, " ██████   █████  ███    ███ ███████");
    print_abs(tx + 0, ty + 1, CLR_GAMEOVER, "██       ██   ██ ████  ████ ██     ");
    print_abs(tx + 0, ty + 2, CLR_GAMEOVER, "██   ███ ███████ ██ ████ ██ █████  ");
    print_abs(tx + 0, ty + 3, CLR_GAMEOVER, "██    ██ ██   ██ ██  ██  ██ ██     ");
    print_abs(tx + 0, ty + 4, CLR_GAMEOVER, " ██████  ██   ██ ██      ██ ███████");
    print_abs(tx + 12, ty + 5, CLR_GAMEOVER, "OVER");

    move_cursor(cx + 4, cy + H - 4);
    printf("%sSCORE FINAL%s    %s%6d%s", CLR_DIM, CLR_RESET, CLR_SCORE, m->score, CLR_RESET);
    move_cursor(cx + 28, cy + H - 4);
    printf("%sHI-SCORE%s    %s%6d%s", CLR_DIM, CLR_RESET, CLR_TITLE, m->high_score, CLR_RESET);

    move_cursor(cx + 4, cy + H - 3);
    printf("%sENTER%s menu  ·  %sH%s scores  ·  %sQ%s sair",
           CLR_CYAN, CLR_DIM, CLR_CYAN, CLR_DIM, CLR_CYAN, CLR_DIM);

    view_flush();
}

/* ======================== VITORIA ======================== */

void view_draw_win(GameModel *m)
{
    /* Flash dramático nas paredes */
    const char *flash_colors[] = {
        CLR_TITLE, CLR_TITLE_ALT, CLR_GREEN, CLR_CYAN, CLR_MAGENTA, CLR_TITLE};
    for (int f = 0; f < 12; f++)
    {
        const char *clr = flash_colors[f % 6];
        for (int y = 0; y < MAP_H; y++)
            for (int x = 0; x < MAP_W; x++)
                if (m->grid[y][x] == TILE_WALL)
                {
                    const char *g = wall_glyph(m, x, y);
                    move_cursor(OFFSET_X + x * CELL_W, OFFSET_Y + y);
                    printf("%s%s%s", clr, g, CLR_RESET);
                }
        view_flush();
        sleep_ms(120);
    }

    int W = 56, H = 18;
    int cx = OFFSET_X + (MAP_W * CELL_W - W) / 2;
    int cy = OFFSET_Y + (MAP_H - H) / 2;
    draw_box_shadow(cx, cy, W, H);

    print_abs(cx + 12, cy + 2, CLR_WIN_CLR, "★  L A B I R I N T O   C O M P L E T O  ★");

    move_cursor(cx + 4, cy + 4);
    printf("%sSCORE FINAL%s   %s%d%s    %sNIVEL%s   %s%d%s",
           CLR_DIM, CLR_RESET, CLR_TITLE, m->score, CLR_RESET,
           CLR_DIM, CLR_RESET, CLR_CYAN, m->level, CLR_RESET);

    /* Benchmark de sorting */
    move_cursor(cx + 4, cy + 6);
    printf("%sBENCHMARK DE ORDENAÇÃO  (μs)%s", CLR_GREEN, CLR_RESET);

    const char *sort_names[7] = {"Bubble", "Selection", "Insertion", "Shell", "Merge", "Quick", "Heap"};

    long long max_t = 1;
    for (int i = 0; i < 7; i++)
        if (m->sort_times[i] > max_t)
            max_t = m->sort_times[i];

    for (int i = 0; i < 7; i++)
    {
        int rr = cy + 7 + i;
        move_cursor(cx + 4, rr);
        printf("%s%-10s%s ", CLR_CYAN, sort_names[i], CLR_RESET);

        int bw = 26;
        int filled = (int)((m->sort_times[i] * bw) / max_t);
        if (filled < 1 && m->sort_times[i] > 0)
            filled = 1;
        if (filled > bw)
            filled = bw;
        printf("%s", CLR_TITLE_ALT);
        for (int j = 0; j < filled; j++)
            printf("█");
        printf("%s", CLR_DIM2);
        for (int j = filled; j < bw; j++)
            printf("░");
        printf("%s  %s%6lld%s μs",
               CLR_RESET, CLR_SCORE, m->sort_times[i], CLR_RESET);
    }

    /* M01: destaca o sort mais rápido */
    {
        int fastest = 0;
        for (int i = 1; i < 7; i++)
            if (m->sort_times[i] > 0 &&
                (m->sort_times[fastest] == 0 || m->sort_times[i] < m->sort_times[fastest]))
                fastest = i;
        move_cursor(cx + 4, cy + H - 3);
        printf("%sSort mais rapido: %s%s (%lld%sμs%s)%s",
               CLR_DIM, CLR_GREEN, sort_names[fastest],
               m->sort_times[fastest], CLR_DIM, CLR_GREEN, CLR_RESET);
    }

    move_cursor(cx + 4, cy + H - 2);
    printf("%sPressione ENTER para continuar%s", CLR_DIM, CLR_RESET);

    view_flush();
}

/* ======================== HIGH SCORES (com pódio) ======================== */

void view_draw_scores(GameModel *m)
{
    view_clear();

    int W = 64, H = 42; /* H expandido para RF01/RF02/RF06/M02 */
    int cx = 6, cy = 1;
    draw_box_shadow(cx, cy, W, H);

    print_abs(cx + 16, cy + 2, CLR_TITLE,
              "★  H I G H   S C O R E S  ★");
    print_abs(cx + 18, cy + 3, CLR_DIM,
              "BST + Quick Sort em tempo real");

    int scores[20];
    char names[20][16];
    int count = 0;
    bst_inorder_rev(m->score_tree, scores, names, &count, 10);

    int sorted[20];
    memcpy(sorted, scores, count * sizeof(int));
    if (count > 1)
        quick_sort(sorted, 0, count - 1);

    /* ── Pódio para top 3 ── */
    int podium_y = cy + 5;
    int col2 = cx + 8;
    int col1 = cx + 24;
    int col3 = cx + 44;

    if (count >= 2)
    {
        char buf[48];
        snprintf(buf, sizeof(buf), " %-7s ", names[1]);
        print_abs(col2, podium_y, CLR_SUBTITLE, buf);
        snprintf(buf, sizeof(buf), " %5d ", scores[1]);
        print_abs(col2, podium_y + 1, CLR_CYAN, buf);
    }
    if (count >= 1)
    {
        char buf[48];
        snprintf(buf, sizeof(buf), "  ★ %-5s ★", names[0]);
        print_abs(col1, podium_y - 1, CLR_TITLE, buf);
        snprintf(buf, sizeof(buf), "    %6d  ", scores[0]);
        print_abs(col1, podium_y, CLR_TITLE, buf);
    }
    if (count >= 3)
    {
        char buf[48];
        snprintf(buf, sizeof(buf), " %-7s ", names[2]);
        print_abs(col3, podium_y + 2, CLR_SUBTITLE, buf);
        snprintf(buf, sizeof(buf), " %5d ", scores[2]);
        print_abs(col3, podium_y + 3, CLR_ORANGE, buf);
    }

    /* Blocos do pódio */
    if (count >= 2)
    {
        print_abs(col2, podium_y + 2, CLR_CYAN, " ┌─────┐ ");
        print_abs(col2, podium_y + 3, CLR_CYAN, " │  2  │ ");
        print_abs(col2, podium_y + 4, CLR_CYAN, " │     │ ");
        print_abs(col2, podium_y + 5, CLR_CYAN, " └─────┘ ");
    }
    if (count >= 1)
    {
        print_abs(col1, podium_y + 1, CLR_TITLE, "  ┌─────┐  ");
        print_abs(col1, podium_y + 2, CLR_TITLE, "  │  1  │  ");
        print_abs(col1, podium_y + 3, CLR_TITLE, "  │     │  ");
        print_abs(col1, podium_y + 4, CLR_TITLE, "  │     │  ");
        print_abs(col1, podium_y + 5, CLR_TITLE, "  └─────┘  ");
    }
    if (count >= 3)
    {
        print_abs(col3, podium_y + 4, CLR_ORANGE, " ┌─────┐ ");
        print_abs(col3, podium_y + 5, CLR_ORANGE, " └─────┘ ");
    }

    /* ── Tabela 4-10 ── */
    int ty = cy + 15;
    move_cursor(cx + 4, ty);
    printf("%s  POS   NOME           PONTOS      GRADE%s", CLR_DIM, CLR_RESET);
    move_cursor(cx + 4, ty + 1);
    printf("%s──────────────────────────────────────────%s", CLR_DIM2, CLR_RESET);

    const char *grades[] = {"S+", "S", "A+", "A", "B+", "B", "C+", "C", "D", "F"};
    const char *gclr[] = {
        CLR_TITLE, CLR_TITLE, CLR_GREEN, CLR_GREEN,
        CLR_CYAN, CLR_CYAN, CLR_MAGENTA, CLR_MAGENTA,
        CLR_ORANGE, CLR_GAMEOVER};

    for (int i = 3; i < 10; i++)
    {
        move_cursor(cx + 4, ty + 2 + (i - 3));
        if (i < count)
        {
            printf("  %s%2d.%s   %s%-10s%s   %s%7d%s pts    %s%2s%s",
                   CLR_DIM, i + 1, CLR_RESET,
                   CLR_SUBTITLE, names[i], CLR_RESET,
                   CLR_SCORE, scores[i], CLR_RESET,
                   gclr[i], grades[i], CLR_RESET);
        }
        else
        {
            printf("  %s%2d.   ---           -------         -%s",
                   CLR_DIM2, i + 1, CLR_RESET);
        }
    }

    /* M02/RF01: busca demonstrativa na BST — linha destacada no topo da seção inferior */
    int info_y = cy + H - 15;
    move_cursor(cx + 4, info_y);
    printf("%s────────────────────────────────────────────────────────%s", CLR_DIM2, CLR_RESET);

    /* RF01: INSERT + SEARCH demonstrativo */
    move_cursor(cx + 4, info_y + 1);
    printf("%s BST OPS%s", CLR_PANEL_HDR, CLR_RESET);

    move_cursor(cx + 4, info_y + 2);
    {
        BSTNode *bmax = bst_max(m->score_tree);
        BSTNode *bmin = bst_min(m->score_tree);
        if (bmax)
        {
            BSTNode *found = bst_search(m->score_tree, bmax->score); /* RF01 */
            printf("  %sbst_search(%d)%s → %s%s%s  %s| h=%-2d n=%-2d min=%-5d max=%-5d%s",
                   CLR_CYAN, bmax->score, CLR_RESET,
                   CLR_GREEN, found ? found->name : "NULL", CLR_RESET,
                   CLR_DIM,
                   bst_height(m->score_tree), bst_count(m->score_tree), /* RF03 */
                   bmin ? bmin->score : 0, bmax ? bmax->score : 0,
                   CLR_RESET);
        }
    }

    /* RF02: demo visual dos 3 casos de remoção BST */
    move_cursor(cx + 4, info_y + 3);
    printf("  %sbst_remove casos:%s", CLR_CYAN, CLR_RESET);
    move_cursor(cx + 6, info_y + 4);
    printf("%s[1] folha      → remove nó sem filhos (simples free)%s", CLR_DIM, CLR_RESET);
    move_cursor(cx + 6, info_y + 5);
    printf("%s[2] 1 filho    → substitui nó pelo único filho%s", CLR_DIM, CLR_RESET);
    move_cursor(cx + 6, info_y + 6);
    printf("%s[3] 2 filhos   → substitui pelo sucessor in-order (bst_min do sub-dir)%s", CLR_DIM, CLR_RESET);

    /* M02: ASCII art da BST — coluna direita */
    {
        char ast_buf[12][128];
        int ast_lines = 0;
        bst_print_ascii(m->score_tree, ast_buf, &ast_lines, 12); /* M02 */
        int ax = cx + W - 28, ay = info_y + 1;
        move_cursor(ax, ay);
        printf("%s BST estrutura:%s", CLR_PANEL_HDR, CLR_RESET);
        for (int i = 0; i < ast_lines && i < 11; i++)
        {
            move_cursor(ax, ay + 1 + i);
            printf("%s%s%s", CLR_DIM2, ast_buf[i], CLR_RESET);
        }
    }

    /* RF06: 7 sorts com benchmark na tela de ranking */
    int sort_y = info_y + 7;
    move_cursor(cx + 4, sort_y);
    printf("%s────────────────────────────────────────────────────────%s", CLR_DIM2, CLR_RESET);
    move_cursor(cx + 4, sort_y + 1);
    printf("%s 7 SORTS — benchmark (μs)%s", CLR_PANEL_HDR, CLR_RESET);

    {
        const char *snames[7] = {"Bubble", "Select", "Insert", "Shell", "Merge", "Quick", "Heap"};
        long long max_t = 1;
        for (int i = 0; i < 7; i++)
            if (m->sort_times[i] > max_t)
                max_t = m->sort_times[i];

        /* dois por linha para caber na largura */
        for (int i = 0; i < 7; i++)
        {
            int col = (i % 2 == 0) ? cx + 5 : cx + 34;
            int row = sort_y + 2 + (i / 2);
            move_cursor(col, row);

            int bw = 10;
            int filled = (max_t > 0) ? (int)(m->sort_times[i] * bw / max_t) : 0;
            if (filled < 1 && m->sort_times[i] > 0)
                filled = 1;
            if (filled > bw)
                filled = bw;

            printf("%s%-6s%s ", CLR_CYAN, snames[i], CLR_RESET);
            printf("%s", CLR_TITLE_ALT);
            for (int j = 0; j < filled; j++)
                printf("█");
            printf("%s", CLR_DIM2);
            for (int j = filled; j < bw; j++)
                printf("░");
            printf("%s %s%4lldμs%s", CLR_RESET, CLR_SCORE, m->sort_times[i], CLR_RESET);
        }

        /* M01: mais rápido */
        int fastest = 0;
        for (int i = 1; i < 7; i++)
            if (m->sort_times[i] > 0 &&
                (m->sort_times[fastest] == 0 || m->sort_times[i] < m->sort_times[fastest]))
                fastest = i;
        move_cursor(cx + 34, sort_y + 2 + 3); /* linha livre */
        printf("%s▶ mais rápido: %s%s%s", CLR_DIM, CLR_GREEN, snames[fastest], CLR_RESET);
    }

    move_cursor(cx + 4, cy + H - 2);
    printf("%sENTER para voltar ao menu%s", CLR_DIM, CLR_RESET);

    view_flush();
}

/* ======================== MODO EXPLICAÇÃO ======================== */

void view_draw_help(GameModel *m)
{
    (void)m;
    view_clear();

    int W = 68, H = 34;
    int bx = 4, by = 2;
    draw_box_shadow(bx, by, W, H);

    print_abs(bx + 22, by + 2, CLR_TITLE, "★  M O D O   E X P L I C A C A O  ★");
    print_abs(bx + 18, by + 3, CLR_DIM, "Como ganhar + estruturas por trás do jogo");

    int r = by + 5;

    move_cursor(bx + 3, r++);
    printf("%s● OBJETIVO%s", CLR_GREEN, CLR_RESET);
    move_cursor(bx + 5, r++);
    printf("%sColete todos os pontos do labirinto sem ser pego.%s", CLR_SUBTITLE, CLR_RESET);
    move_cursor(bx + 5, r++);
    printf("%sZerou os pontos → próximo nível.%s", CLR_SUBTITLE, CLR_RESET);
    r++;

    move_cursor(bx + 3, r++);
    printf("%s● POWER PELLET  %s ●  %s(50 pts)%s",
           CLR_GREEN, CLR_POWER, CLR_DIM, CLR_RESET);
    move_cursor(bx + 5, r++);
    printf("%sFantasmas viram azuis e podem ser comidos por:%s", CLR_SUBTITLE, CLR_RESET);
    move_cursor(bx + 5, r++);
    printf("  %s200 → 400 → 800 → 1600 pts%s (combo dobra a cada um)",
           CLR_ORANGE, CLR_RESET);
    r++;

    move_cursor(bx + 3, r++);
    printf("%s● FANTASMAS E SUAS IA%s", CLR_GREEN, CLR_RESET);
    move_cursor(bx + 5, r++);
    printf("%sᗣ%s %sBlinky%s vermelho: %sDijkstra%s (caminho mínimo)",
           CLR_BLINKY, CLR_RESET, CLR_BLINKY, CLR_RESET, CLR_CYAN, CLR_RESET);
    move_cursor(bx + 5, r++);
    printf("%sᗣ%s %sPinky%s  rosa:     %sBFS%s (largura, antecipa Pac-Man)",
           CLR_PINKY, CLR_RESET, CLR_PINKY, CLR_RESET, CLR_CYAN, CLR_RESET);
    move_cursor(bx + 5, r++);
    printf("%sᗣ%s %sInky%s   ciano:    %sDFS%s (profundidade, imprevisível)",
           CLR_INKY, CLR_RESET, CLR_INKY, CLR_RESET, CLR_CYAN, CLR_RESET);
    move_cursor(bx + 5, r++);
    printf("%sᗣ%s %sClyde%s  laranja:  %sManhattan%s (distância simples)",
           CLR_CLYDE, CLR_RESET, CLR_CLYDE, CLR_RESET, CLR_CYAN, CLR_RESET);
    r++;

    move_cursor(bx + 3, r++);
    printf("%s● CONTROLES%s", CLR_GREEN, CLR_RESET);
    move_cursor(bx + 5, r++);
    printf("%sW A S D%s ou %s← ↑ ↓ →%s   mover Pac-Man",
           CLR_CYAN, CLR_RESET, CLR_CYAN, CLR_RESET);
    move_cursor(bx + 5, r++);
    printf("%sP%s pausa    %sQ%s sair    %sH%s scores",
           CLR_CYAN, CLR_RESET, CLR_CYAN, CLR_RESET, CLR_CYAN, CLR_RESET);
    r++;

    move_cursor(bx + 3, r++);
    printf("%s● AUTO-PLAY%s", CLR_GREEN, CLR_RESET);
    move_cursor(bx + 5, r++);
    printf("%sSimulated Annealing planeja vários passos à frente.%s",
           CLR_SUBTITLE, CLR_RESET);
    move_cursor(bx + 5, r++);
    printf("%sNo power, muda para HUNT e prioriza fantasmas vulneráveis.%s",
           CLR_SUBTITLE, CLR_RESET);
    r++;

    /* M08: seção didática de estruturas de dados */
    move_cursor(bx + 3, r++);
    printf("%s● ESTRUTURAS DE DADOS%s", CLR_GREEN, CLR_RESET);
    move_cursor(bx + 5, r++);
    printf("%s●%s %sBST%s     O(h) busca/inserção — ranking de high scores",
           CLR_CYAN, CLR_RESET, CLR_CYAN, CLR_RESET);
    move_cursor(bx + 5, r++);
    printf("%s●%s %sAVL%s     O(log n) garantido — auto-balanceada — power-ups",
           CLR_CYAN, CLR_RESET, CLR_CYAN, CLR_RESET);
    move_cursor(bx + 5, r++);
    printf("%s●%s %sGrafo%s   V=%d vértices — lista + matriz adj. — labirinto",
           CLR_CYAN, CLR_RESET, CLR_CYAN, CLR_RESET, MAP_H * MAP_W);
    move_cursor(bx + 5, r++);
    printf("%s●%s %sSorts%s   7 algoritmos O(n²)→O(n log n) — benchmark na vitória",
           CLR_CYAN, CLR_RESET, CLR_CYAN, CLR_RESET);
    move_cursor(bx + 5, r++);
    printf("%s●%s %sDebug%s   tecla %sD%s sobrepõe distâncias BFS/Dijkstra no mapa",
           CLR_CYAN, CLR_RESET, CLR_CYAN, CLR_RESET, CLR_TITLE, CLR_RESET);

    move_cursor(bx + 3, by + H - 3);
    printf("%sENTER / Esc — voltar ao menu%s", CLR_DIM, CLR_RESET);

    view_flush();
}

/* ============================================================
 *  M04 — TRANSICAO WIPE ENTRE TELAS
 * ============================================================ */

/**
 * view_transition_wipe — varredura vertical de tela               [M04]
 * dir=0: de cima para baixo; dir=1: de baixo para cima
 */
void view_transition_wipe(int dir)
{ /* M04 */
    int rows = MAP_H + OFFSET_Y + 4;
    for (int i = 0; i < rows; i++)
    {
        int row = (dir == 0) ? i : (rows - 1 - i);
        printf("\033[%d;1H", row + 1);
        for (int c = 0; c < 90; c++)
            printf(" ");
        view_flush();
        sleep_ms(2);
    }
}

/* ============================================================
 *  M06/P05 — DEBUG OVERLAY (tecla D)
 * ============================================================ */

/**
 * view_draw_debug_overlay — sobrepõe distâncias BFS/Dijkstra      [M06/P05]
 * Exibe o menor valor entre bfs_dist e dijkstra_dist em cada célula walkable.
 */
/**
 * view_draw_debug_overlay — exibe distâncias BFS e Dijkstra sobre o mapa [P05]
 * Complexidade: O(MAP_W × MAP_H) — renderiza números em cada célula
 */
void view_draw_debug_overlay(GameModel *m)
{ /* M06/P05 */
    if (!m->debug_mode)
        return;
    for (int y = 0; y < MAP_H; y++)
    {
        for (int x = 0; x < MAP_W; x++)
        {
            if (m->grid[y][x] == TILE_WALL || m->grid[y][x] == TILE_DOOR)
                continue;
            int v = model_coord_to_vertex(x, y);
            int bd = m->bfs_dist[v];
            int dd = m->dijkstra_dist[v];
            int d = (bd < dd) ? bd : dd;
            if (d == INF || d < 0)
                continue;
            printf("\033[%d;%dH", OFFSET_Y + y + 1, OFFSET_X + x * CELL_W + 1);
            printf("%s%2d%s", CLR_DIM, d % 100, CLR_RESET);
        }
    }
    view_flush();
}

/* ============================================================
 *  M07 — MENU DE PAUSA COM ESTATISTICAS
 * ============================================================ */

/**
 * view_draw_pause_stats — box de pausa com stats da partida       [M07]
 */
void view_draw_pause_stats(GameModel *m)
{ /* M07 */
    int W = 27, H = 13;
    int cx = OFFSET_X + (MAP_W * CELL_W - W) / 2;
    int cy = OFFSET_Y + (MAP_H - H) / 2;

    /* sombra */
    for (int i = 1; i <= H; i++)
    {
        printf("\033[%d;%dH%s  %s", cy + i + 1, cx + W + 1, CLR_DIM2, CLR_RESET);
    }
    for (int i = 0; i < W + 2; i++)
    {
        printf("\033[%d;%dH%s %s", cy + H + 1, cx + 1 + i, CLR_DIM2, CLR_RESET);
    }

    /* borda */
    printf("\033[%d;%dH%s┌", cy + 1, cx + 1, CLR_TITLE);
    for (int i = 0; i < W - 2; i++)
        printf("─");
    printf("┐%s", CLR_RESET);

    printf("\033[%d;%dH%s│%s  %s── PAUSA ──%s%*s%s│%s",
           cy + 2, cx + 1, CLR_TITLE, CLR_RESET,
           CLR_TITLE, CLR_RESET,
           W - 14, "", CLR_TITLE, CLR_RESET);

    char row[64];
    const char *rows[9];
    char r0[40], r1[40], r2[40], r3[40], r4[40];
    snprintf(r0, sizeof(r0), " Score atual : %d", m->score);
    snprintf(r1, sizeof(r1), " Vidas       : %d", m->lives);
    snprintf(r2, sizeof(r2), " Pellets     : %d/%d",
             m->total_pellets - m->pellets_left, m->total_pellets);
    snprintf(r3, sizeof(r3), " Nível       : %d", m->level);
    snprintf(r4, sizeof(r4), " Power timer : %ds",
             m->power_timer > 0 ? m->power_timer / 12 : 0);
    (void)row;
    rows[0] = r0;
    rows[1] = r1;
    rows[2] = r2;
    rows[3] = r3;
    rows[4] = r4;
    rows[5] = "";
    rows[6] = "  P  continuar";
    rows[7] = "  Q  sair";
    rows[8] = NULL;

    for (int i = 0; rows[i] != NULL; i++)
    {
        printf("\033[%d;%dH%s│%s%-*s%s│%s",
               cy + 3 + i, cx + 1,
               CLR_TITLE, CLR_RESET,
               W - 2, rows[i],
               CLR_TITLE, CLR_RESET);
    }

    printf("\033[%d;%dH%s└", cy + H, cx + 1, CLR_TITLE);
    for (int i = 0; i < W - 2; i++)
        printf("─");
    printf("┘%s", CLR_RESET);

    view_flush();
}

/* ============================================================
 *  P02 — LEITURA DE NOME DO JOGADOR
 * ============================================================ */

/**
 * view_read_name — lê nome do jogador char a char com echo        [P02]
 * Requer terminal em modo raw (já configurado pela view).
 */
/**
 * view_read_name — lê nome do jogador char-a-char com echo [P02]
 * Complexidade: O(max_len) — lé até max_len caracteres
 */
void view_read_name(char *buf, int max_len)
{ /* P02 */
    int len = 0;
    buf[0] = '\0';

    int cx = OFFSET_X + MAP_W * CELL_W / 2 - 10;
    int cy = OFFSET_Y + MAP_H / 2 + 2;

    while (1)
    {
        printf("\033[%d;%dH%s Seu nome: %s%-15s%s",
               cy + 1, cx + 1, CLR_TITLE, CLR_SCORE, buf, CLR_RESET);
        printf("\033[%d;%dH%s_%s",
               cy + 1, cx + 11 + len, CLR_DIM, CLR_RESET);
        view_flush();

        int ch = getch_custom();
        if (ch == '\r' || ch == '\n')
            break;
        if ((ch == 127 || ch == 8) && len > 0)
        {
            /* apaga ultimo caractere */
            printf("\033[%d;%dH  ", cy + 1, cx + 10 + len);
            len--;
            buf[len] = '\0';
        }
        else if (len < max_len - 1 && ch >= 32 && ch < 127)
        {
            buf[len++] = (char)ch;
            buf[len] = '\0';
        }
    }
    if (len == 0)
    {
        strncpy(buf, "YOU", max_len - 1);
        buf[max_len - 1] = '\0';
    }
    /* limpa linha do prompt */
    printf("\033[%d;%dH%*s", cy + 1, cx + 1, 30, "");
}
