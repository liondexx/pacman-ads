/*
 * ============================================================
 *  MODEL — Logica do jogo e estruturas de dados
 * ============================================================
 */

#include "pacman.h"

/* ============================================================
 *  MAPA CLASSICO DO PAC-MAN (28x31)
 * ============================================================ */

static const char *raw_map[MAP_H] = {
    "############################",
    "#............##............#",
    "#.####.#####.##.#####.####.#",
    "#o####.#####.##.#####.####o#",
    "#.####.#####.##.#####.####.#",
    "#..........................#",
    "#.####.##.########.##.####.#",
    "#.####.##.########.##.####.#",
    "#......##....##....##......#",
    "######.##### ## #####.######",
    "     #.##### ## #####.#     ",
    "     #.##          ##.#     ",
    "     #.## ###--### ##.#     ",
    "######.## #GGGGGG# ##.######",
    "T     .   #GGGGGG#   .     T",
    "######.## #GGGGGG# ##.######",
    "     #.## ######## ##.#     ",
    "     #.##          ##.#     ",
    "     #.## ######## ##.#     ",
    "######.## ######## ##.######",
    "#............##............#",
    "#.####.#####.##.#####.####.#",
    "#.####.#####.##.#####.####.#",
    "#o..##.......  .......##..o#",
    "###.##.##.########.##.##.###",
    "###.##.##.########.##.##.###",
    "#......##....##....##......#",
    "#.##########.##.##########.#",
    "#.##########.##.##########.#",
    "#..........................#",
    "############################"};

static const char *map_names[MAP_COUNT] = {
    "Classico",
    "Arena aberta",
    "Tuneis multiplos",
    "Labirinto"};

const char *model_map_name(int index)
{
    if (index < 0 || index >= MAP_COUNT)
        return map_names[0];
    return map_names[index];
}

static void map_set_tile(GameModel *m, int x, int y, int tile)
{
    if (x < 0 || x >= MAP_W || y < 0 || y >= MAP_H)
        return;
    m->grid[y][x] = tile;
}

static void model_apply_map_variant(GameModel *m)
{
    if (m->map_selected == 1)
    {
        /* Arena mais aberta: corredores centrais extras e rotas laterais. */
        for (int y = 2; y < MAP_H - 2; y++)
        {
            if (y >= 11 && y <= 17)
                continue;
            map_set_tile(m, 13, y, TILE_PELLET);
            map_set_tile(m, 14, y, TILE_PELLET);
        }
        for (int x = 2; x < MAP_W - 2; x++)
        {
            if (x >= 11 && x <= 16)
                continue;
            map_set_tile(m, x, 17, TILE_PELLET);
        }
        map_set_tile(m, 1, 1, TILE_POWER);
        map_set_tile(m, 26, 1, TILE_POWER);
        map_set_tile(m, 1, 29, TILE_POWER);
        map_set_tile(m, 26, 29, TILE_POWER);
    }
    else if (m->map_selected == 2)
    {
        /* Tuneis multiplos: corredores horizontais e verticais abertos. */
        /* Cria 3 corredores horizontais principais */
        for (int x = 2; x < MAP_W - 2; x++)
        {
            if (x >= 11 && x <= 16)
                continue;
            map_set_tile(m, x, 8, TILE_PELLET);
            map_set_tile(m, x, 15, TILE_PELLET);
            map_set_tile(m, x, 22, TILE_PELLET);
        }
        /* Cria 4 corredores verticais para conectar */
        for (int y = 2; y < MAP_H - 2; y++)
        {
            map_set_tile(m, 7, y, TILE_PELLET);
            map_set_tile(m, 13, y, TILE_PELLET);
            map_set_tile(m, 14, y, TILE_PELLET);
            map_set_tile(m, 20, y, TILE_PELLET);
        }
        /* Power pellets nos cantos */
        map_set_tile(m, 2, 2, TILE_POWER);
        map_set_tile(m, 25, 2, TILE_POWER);
        map_set_tile(m, 2, 28, TILE_POWER);
        map_set_tile(m, 25, 28, TILE_POWER);
    }
    else if (m->map_selected == 3)
    {
        /* Labirinto rapido: menos paredes, mais rotas para movimento rápido. */
        /* Cria alguns blocos espaçados para desafio */
        for (int y = 5; y < MAP_H - 5; y += 8)
        {
            for (int x = 4; x < MAP_W - 4; x += 6)
            {
                if (x >= 11 && x <= 16)
                    continue;
                map_set_tile(m, x, y, TILE_WALL);
                map_set_tile(m, x + 2, y, TILE_WALL);
            }
        }
        /* Deixa tuneis abertos para passagem */
        for (int x = 3; x < MAP_W - 3; x += 5)
        {
            map_set_tile(m, x, 10, TILE_PELLET);
            map_set_tile(m, x, 20, TILE_PELLET);
        }
        map_set_tile(m, 1, 5, TILE_POWER);
        map_set_tile(m, 26, 5, TILE_POWER);
        map_set_tile(m, 1, 25, TILE_POWER);
        map_set_tile(m, 26, 25, TILE_POWER);
    }
}

static void model_recount_pellets(GameModel *m)
{
    m->pellets_left = 0;
    m->total_pellets = 0;
    for (int y = 0; y < MAP_H; y++)
    {
        for (int x = 0; x < MAP_W; x++)
        {
            if (m->grid[y][x] == TILE_PELLET || m->grid[y][x] == TILE_POWER)
            {
                m->pellets_left++;
                m->total_pellets++;
            }
        }
    }
}

/* ============================================================
 *  BST — Arvore Binaria de Busca (High Scores)
 * ============================================================ */

/**
 * bst_create_node — aloca um novo nó da BST
 * Complexidade: O(1)
 */
BSTNode *bst_create_node(int score, const char *name)
{
    BSTNode *n = (BSTNode *)malloc(sizeof(BSTNode));
    if (!n)
    {
        fprintf(stderr, "FATAL: malloc falhou em %s\n", __func__);
        exit(1);
    } /* P04 */
    n->score = score;
    strncpy(n->name, name, 15);
    n->name[15] = '\0';
    n->left = n->right = NULL;
    return n;
}

/**
 * bst_insert — insere score na BST (árvore binária de busca)      [RF01]
 * Complexidade: O(h), h = altura. h=O(log n) balanceada, O(n) degenerada.
 */
BSTNode *bst_insert(BSTNode *root, int score, const char *name)
{ /* RF01 */
    if (!root)
        return bst_create_node(score, name);
    if (score < root->score)
        root->left = bst_insert(root->left, score, name);
    else
        root->right = bst_insert(root->right, score, name);
    /* Duplicatas vão para a direita */
    return root;
}

/**
 * bst_search — busca score na BST                                  [RF01]
 * Complexidade: O(h)
 */
BSTNode *bst_search(BSTNode *root, int score)
{ /* RF01 */
    if (!root || root->score == score)
        return root;
    if (score < root->score)
        return bst_search(root->left, score);
    return bst_search(root->right, score);
}

/**
 * bst_min — encontra nó com score mínimo (leftmost)
 * Complexidade: O(h), h = altura da árvore
 */
BSTNode *bst_min(BSTNode *root)
{
    if (!root)
        return NULL;
    while (root->left)
        root = root->left;
    return root;
}

/**
 * bst_max — encontra nó com score máximo (rightmost)
 * Complexidade: O(h), h = altura da árvore
 */
BSTNode *bst_max(BSTNode *root)
{
    if (!root)
        return NULL;
    while (root->right)
        root = root->right;
    return root;
}

/**
 * bst_remove — remove score da BST tratando 3 casos               [RF02]
 * Complexidade: O(h)
 */
BSTNode *bst_remove(BSTNode *root, int score)
{
    if (!root)
        return NULL;
    if (score < root->score)
    {
        root->left = bst_remove(root->left, score);
    }
    else if (score > root->score)
    {
        root->right = bst_remove(root->right, score);
    }
    else
    {
        /* No encontrado */
        if (!root->left)
        {
            BSTNode *tmp = root->right;
            free(root);
            return tmp; /* RF02: caso 1 — folha ou filho único direito */
        }
        if (!root->right)
        {
            BSTNode *tmp = root->left;
            free(root);
            return tmp; /* RF02: caso 2 — filho único esquerdo */
        }
        /* RF02: caso 3 — dois filhos: substitui pelo sucessor in-order */
        BSTNode *succ = bst_min(root->right);
        root->score = succ->score;
        strncpy(root->name, succ->name, 15);
        root->right = bst_remove(root->right, succ->score);
    }
    return root;
}

/**
 * bst_height — altura máxima da BST (profundidade)                [RF03]
 * Complexidade: O(n)
 */
int bst_height(BSTNode *root)
{
    if (!root)
        return 0;
    int lh = bst_height(root->left);
    int rh = bst_height(root->right);
    return 1 + (lh > rh ? lh : rh);
}

/**
 * bst_count — total de nós (scores cadastrados)                   [RF03]
 * Complexidade: O(n)
 */
int bst_count(BSTNode *root)
{
    if (!root)
        return 0;
    return 1 + bst_count(root->left) + bst_count(root->right);
}

/**
 * bst_inorder_rev — travessia in-order reversa (maior→menor) para ranking [RF03]
 * Complexidade: O(n)
 */
/* Travessia in-order reversa (maior para menor) */
void bst_inorder_rev(BSTNode *root, int *arr, char names[][16], int *count, int max)
{
    if (!root || *count >= max)
        return;
    bst_inorder_rev(root->right, arr, names, count, max);
    if (*count < max)
    {
        arr[*count] = root->score;
        strncpy(names[*count], root->name, 15);
        names[*count][15] = '\0';
        (*count)++;
    }
    bst_inorder_rev(root->left, arr, names, count, max);
}

/**
 * bst_inorder — travessia em-ordem (menor→maior) preenchendo array
 * Complexidade: O(n), n = número de nós
 */
void bst_inorder(BSTNode *root, int *arr, int *count, int max)
{
    if (!root || *count >= max)
        return;
    bst_inorder(root->left, arr, count, max);
    if (*count < max)
    {
        arr[*count] = root->score;
        (*count)++;
    }
    bst_inorder(root->right, arr, count, max);
}

/**
 * bst_free — libera recursivamente todos os nós da BST
 * Complexidade: O(n), n = número de nós (pós-ordem)
 */
void bst_free(BSTNode *root)
{
    if (!root)
        return;
    bst_free(root->left);
    bst_free(root->right);
    free(root);
}

/* ============================================================
 *  M02 — BST ASCII ART
 * ============================================================ */

/**
 * bst_ascii_helper — recursão interna para bst_print_ascii        [M02]
 * Preenche buf linha a linha usando ├── └── │
 */
static void bst_ascii_helper(BSTNode *node, const char *prefix, int is_right,
                             char buf[][128], int *lines, int max)
{
    if (*lines >= max)
        return;
    /* Linha do nó atual */
    if (node)
    {
        snprintf(buf[(*lines)++], 128, "%s%s%d (%s)",
                 prefix,
                 is_right ? "\xe2\x94\x9c\xe2\x94\x80\xe2\x94\x80 " : "\xe2\x94\x94\xe2\x94\x80\xe2\x94\x80 ",
                 node->score, node->name);
    }
    else
    {
        snprintf(buf[(*lines)++], 128, "%s%s[NULL]",
                 prefix,
                 is_right ? "\xe2\x94\x9c\xe2\x94\x80\xe2\x94\x80 " : "\xe2\x94\x94\xe2\x94\x80\xe2\x94\x80 ");
        return;
    }
    if (!node->left && !node->right)
        return;

    /* Prefixo para filhos: "│   " ou "    " */
    char child_prefix[256];
    snprintf(child_prefix, sizeof(child_prefix), "%s%s",
             prefix,
             is_right ? "\xe2\x94\x82   " : "    ");

    bst_ascii_helper(node->right, child_prefix, 1, buf, lines, max);
    bst_ascii_helper(node->left, child_prefix, 0, buf, lines, max);
}

/**
 * bst_print_ascii — exibe a BST em ASCII art                      [M02]
 * Gera no máximo 'max' linhas no buffer buf[][128].
 * Complexidade: O(n)
 */
void bst_print_ascii(BSTNode *root, char buf[][128], int *lines, int max)
{
    *lines = 0;
    if (!root)
    {
        if (max > 0)
            snprintf(buf[(*lines)++], 128, "(BST vazia)");
        return;
    }
    snprintf(buf[(*lines)++], 128, "%d (%s)  [raiz]", root->score, root->name);
    char prefix[256] = "";
    bst_ascii_helper(root->right, prefix, 1, buf, lines, max);
    bst_ascii_helper(root->left, prefix, 0, buf, lines, max);
}

/* ============================================================
 *  P01 — PERSISTENCIA DE SCORES EM ARQUIVO BINARIO
 * ============================================================ */

/**
 * bst_save_helper — travessia in-order para serialização          [P01]
 */
static void bst_save_helper(BSTNode *node, FILE *f)
{
    if (!node)
        return;
    bst_save_helper(node->left, f);
    ScoreRecord r;
    r.score = node->score;
    strncpy(r.name, node->name, 15);
    r.name[15] = '\0';
    fwrite(&r, sizeof(ScoreRecord), 1, f);
    bst_save_helper(node->right, f);
}

/**
 * bst_save — serializa a BST em arquivo binário scores.dat        [P01]
 * Formato: sequência de ScoreRecord, sentinel {-1, ""}
 * Complexidade: O(n)
 */
void bst_save(BSTNode *root, const char *path)
{ /* P01 */
    FILE *f = fopen(path, "wb");
    if (!f)
    {
        fprintf(stderr, "AVISO: nao foi possivel salvar %s\n", path);
        return;
    }
    bst_save_helper(root, f);
    ScoreRecord sentinel;
    sentinel.score = -1;
    sentinel.name[0] = '\0';
    fwrite(&sentinel, sizeof(ScoreRecord), 1, f);
    fclose(f);
}

/**
 * bst_load — carrega BST a partir de arquivo binário              [P01]
 * Retorna NULL se arquivo não existir.
 * Complexidade: O(n log n) — n inserções O(log n) cada
 */
BSTNode *bst_load(const char *path)
{ /* P01 */
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    BSTNode *root = NULL;
    ScoreRecord r;
    while (fread(&r, sizeof(ScoreRecord), 1, f) == 1 && r.score != -1)
    {
        root = bst_insert(root, r.score, r.name);
    }
    fclose(f);
    return root;
}

/* ============================================================
 *  AVL — Arvore Balanceada (Inventario de Power-ups)
 * ============================================================ */

/**
 * avl_height — retorna altura de um nó (O(1) pois armazenada no nó)
 * Complexidade: O(1)
 */
int avl_height(AVLNode *node)
{
    return node ? node->height : 0;
}

static int avl_max(int a, int b) { return a > b ? a : b; }

/**
 * avl_balance_factor — calcula balanço (altura_esq - altura_dir)
 * Complexidade: O(1)
 */
int avl_balance_factor(AVLNode *node)
{
    if (!node)
        return 0;
    return avl_height(node->left) - avl_height(node->right);
}

static void avl_update_height(AVLNode *node)
{
    if (node)
        node->height = 1 + avl_max(avl_height(node->left), avl_height(node->right));
}

/**
 * avl_rotate_right — rotação simples à direita (caso LL)          [RF04]
 * Complexidade: O(1)
 */
/* Rotacao simples a direita */
AVLNode *avl_rotate_right(AVLNode *y)
{ /* RF04: rotação simples direita */
    AVLNode *x = y->left;
    AVLNode *T2 = x->right;
    x->right = y;
    y->left = T2;
    avl_update_height(y);
    avl_update_height(x);
    return x;
}

/**
 * avl_rotate_left — rotação simples à esquerda (caso RR)          [RF04]
 * Complexidade: O(1)
 */
/* Rotacao simples a esquerda */
AVLNode *avl_rotate_left(AVLNode *x)
{ /* RF04: rotação simples esquerda */
    AVLNode *y = x->right;
    AVLNode *T2 = y->left;
    y->left = x;
    x->right = T2;
    avl_update_height(x);
    avl_update_height(y);
    return y;
}

/**
 * avl_rotate_left_right — rotação dupla esquerda-direita (caso LR)[RF04]
 * Complexidade: O(1)
 */
/* Rotacao dupla esquerda-direita */
AVLNode *avl_rotate_left_right(AVLNode *node)
{ /* RF04: rotação dupla LR */
    node->left = avl_rotate_left(node->left);
    return avl_rotate_right(node);
}

/**
 * avl_rotate_right_left — rotação dupla direita-esquerda (caso RL)[RF04]
 * Complexidade: O(1)
 */
/* Rotacao dupla direita-esquerda */
AVLNode *avl_rotate_right_left(AVLNode *node)
{ /* RF04: rotação dupla RL */
    node->right = avl_rotate_right(node->right);
    return avl_rotate_left(node);
}

/* M05: contadores globais estáticos de rotações AVL */
static int _avl_rot_simple = 0;
static int _avl_rot_double = 0;

void avl_get_rotation_counts(int *simple, int *double_r)
{ /* M05 */
    *simple = _avl_rot_simple;
    *double_r = _avl_rot_double;
}
void avl_reset_rotation_counts(void)
{ /* M05 */
    _avl_rot_simple = 0;
    _avl_rot_double = 0;
}

static AVLNode *avl_balance(AVLNode *node)
{
    if (!node)
        return NULL;
    avl_update_height(node);
    int bf = avl_balance_factor(node);

    if (bf > 1)
    {
        if (avl_balance_factor(node->left) >= 0)
        {
            _avl_rot_simple++;             /* M05: rotação simples */
            return avl_rotate_right(node); /* RF04: rotação simples direita */
        }
        else
        {
            _avl_rot_double++;                  /* M05: rotação dupla */
            return avl_rotate_left_right(node); /* RF04: rotação dupla esquerda-direita */
        }
    }
    if (bf < -1)
    {
        if (avl_balance_factor(node->right) <= 0)
        {
            _avl_rot_simple++;            /* M05: rotação simples */
            return avl_rotate_left(node); /* RF04: rotação simples esquerda */
        }
        else
        {
            _avl_rot_double++;                  /* M05: rotação dupla */
            return avl_rotate_right_left(node); /* RF04: rotação dupla direita-esquerda */
        }
    }
    return node;
}

/**
 * avl_insert — insere na AVL com auto-balanceamento               [RF04]
 * Complexidade: O(log n) garantido
 */
AVLNode *avl_insert(AVLNode *root, int key, int value)
{
    if (!root)
    {
        AVLNode *n = (AVLNode *)malloc(sizeof(AVLNode));
        if (!n)
        {
            fprintf(stderr, "FATAL: malloc falhou em %s\n", __func__);
            exit(1);
        } /* P04 */
        n->key = key;
        n->value = value;
        n->height = 1;
        n->left = n->right = NULL;
        return n;
    }
    if (key < root->key)
        root->left = avl_insert(root->left, key, value);
    else if (key > root->key)
        root->right = avl_insert(root->right, key, value);
    else
        root->value += value; /* Acumula quantidade */

    return avl_balance(root);
}

/**
 * avl_search — busca chave na árvore AVL
 * Complexidade: O(log n) garantido (árvore balanceada)
 */
AVLNode *avl_search(AVLNode *root, int key)
{
    if (!root || root->key == key)
        return root;
    if (key < root->key)
        return avl_search(root->left, key);
    return avl_search(root->right, key);
}

/**
 * avl_remove — remove da AVL com auto-balanceamento               [RF04]
 * Complexidade: O(log n) garantido
 */
AVLNode *avl_remove(AVLNode *root, int key)
{
    if (!root)
        return NULL;
    if (key < root->key)
    {
        root->left = avl_remove(root->left, key);
    }
    else if (key > root->key)
    {
        root->right = avl_remove(root->right, key);
    }
    else
    {
        if (!root->left || !root->right)
        {
            AVLNode *tmp = root->left ? root->left : root->right;
            free(root);
            return tmp;
        }
        /* Sucessor in-order */
        AVLNode *succ = root->right;
        while (succ->left)
            succ = succ->left;
        root->key = succ->key;
        root->value = succ->value;
        root->right = avl_remove(root->right, succ->key);
    }
    return avl_balance(root);
}

/**
 * avl_free — libera recursivamente todos os nós da AVL
 * Complexidade: O(n), n = número de nós (pós-ordem)
 */
void avl_free(AVLNode *root)
{
    if (!root)
        return;
    avl_free(root->left);
    avl_free(root->right);
    free(root);
}

/* ============================================================
 *  GRAFO — Representacao do Labirinto
 * ============================================================ */

/**
 * model_coord_to_vertex — converte coordenadas (x,y) em índice de vértice
 * Complexidade: O(1)
 */
int model_coord_to_vertex(int x, int y)
{
    return y * MAP_W + x;
}

/**
 * model_vertex_to_coord — converte índice de vértice em (x,y)
 * Complexidade: O(1)
 */
void model_vertex_to_coord(int v, int *x, int *y)
{
    *x = v % MAP_W;
    *y = v / MAP_W;
}

/**
 * graph_create — aloca grafo com lista e matriz de adjacências    [RF05]
 * Complexidade: O(V²) pela alocação da matriz
 */
Graph *graph_create(int num_vertices)
{
    Graph *g = (Graph *)malloc(sizeof(Graph));
    if (!g)
        return NULL;
    g->num_vertices = num_vertices;

    /* Lista de adjacencias */
    g->adj_list = (AdjNode **)calloc(num_vertices, sizeof(AdjNode *));
    if (!g->adj_list)
    {
        free(g);
        return NULL;
    }

    /* Matriz de adjacencias */
    g->adj_matrix = (int *)calloc(num_vertices * num_vertices, sizeof(int));
    if (!g->adj_matrix)
    {
        free(g->adj_list);
        free(g);
        return NULL;
    }
    g->matrix_allocated = 1;

    return g;
}

/**
 * graph_add_edge — adiciona aresta em AMBAS as representações     [RF05]
 * Complexidade: O(1) para lista e matriz
 */
void graph_add_edge(Graph *g, int u, int v, int weight)
{ /* RF05: representação dupla */
    /* Lista de adjacencias */
    AdjNode *node = (AdjNode *)malloc(sizeof(AdjNode));
    if (!node)
    {
        fprintf(stderr, "FATAL: malloc falhou em %s\n", __func__);
        exit(1);
    } /* P04 */
    node->vertex = v;
    node->weight = weight;
    node->next = g->adj_list[u];
    g->adj_list[u] = node;

    /* Matriz de adjacencias (bidirecional) */
    g->adj_matrix[u * g->num_vertices + v] = weight;
    g->adj_matrix[v * g->num_vertices + u] = weight;
}

/**
 * graph_has_edge_matrix — verifica aresta na matriz de adjacências
 * Complexidade: O(1) — acesso direto ao array
 */
int graph_has_edge_matrix(Graph *g, int u, int v)
{
    return g->adj_matrix[u * g->num_vertices + v] > 0;
}

/**
 * graph_has_edge_list — verifica aresta na lista de adjacências
 * Complexidade: O(deg(u)), deg = grau do vértice u
 */
int graph_has_edge_list(Graph *g, int u, int v)
{
    AdjNode *cur = g->adj_list[u];
    while (cur)
    {
        if (cur->vertex == v)
            return 1;
        cur = cur->next;
    }
    return 0;
}

/**
 * graph_build_from_map — constrói o grafo a partir da grade do labirinto
 * Complexidade: O(V + E), V=MAP_H*MAP_W, E≈arestas válidas
 */
void graph_build_from_map(Graph *g, int grid[MAP_H][MAP_W])
{
    int dirs[4][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
    for (int y = 0; y < MAP_H; y++)
    {
        for (int x = 0; x < MAP_W; x++)
        {
            if (grid[y][x] == TILE_WALL)
                continue;
            int u = model_coord_to_vertex(x, y);
            for (int d = 0; d < 4; d++)
            {
                int nx = x + dirs[d][0];
                int ny = y + dirs[d][1];

                /* Tunel wrap */
                if (nx < 0)
                    nx = MAP_W - 1;
                if (nx >= MAP_W)
                    nx = 0;

                if (ny < 0 || ny >= MAP_H)
                    continue;
                if (grid[ny][nx] == TILE_WALL)
                    continue;
                if (grid[ny][nx] == TILE_DOOR)
                    continue;

                int v = model_coord_to_vertex(nx, ny);
                int weight = 1;
                if (grid[ny][nx] == TILE_TUNNEL)
                    weight = 2; /* Tunel mais lento */

                /* Evita duplicatas na lista */
                if (!graph_has_edge_list(g, u, v))
                    graph_add_edge(g, u, v, weight);
            }
        }
    }
}

void graph_free(Graph *g)
{
    if (!g)
        return;
    for (int i = 0; i < g->num_vertices; i++)
    {
        AdjNode *cur = g->adj_list[i];
        while (cur)
        {
            AdjNode *tmp = cur;
            cur = cur->next;
            free(tmp);
        }
    }
    free(g->adj_list);
    if (g->matrix_allocated)
        free(g->adj_matrix);
    free(g);
}

/* ============================================================
 *  QUEUE — Fila para BFS
 * ============================================================ */

/**
 * queue_create — cria fila vazia
 * Complexidade: O(1)
 */
Queue *queue_create(void)
{
    Queue *q = (Queue *)malloc(sizeof(Queue));
    if (!q)
    {
        fprintf(stderr, "FATAL: malloc falhou em %s\n", __func__);
        exit(1);
    } /* P04 */
    q->front = q->rear = NULL;
    q->size = 0;
    return q;
}

/**
 * queue_push — insere elemento no final da fila
 * Complexidade: O(1)
 */
void queue_push(Queue *q, int data)
{
    QueueNode *n = (QueueNode *)malloc(sizeof(QueueNode));
    if (!n)
    {
        fprintf(stderr, "FATAL: malloc falhou em %s\n", __func__);
        exit(1);
    } /* P04 */
    n->data = data;
    n->next = NULL;
    if (q->rear)
        q->rear->next = n;
    else
        q->front = n;
    q->rear = n;
    q->size++;
}

/**
 * queue_pop — remove e retorna elemento da frente (FIFO)
 * Complexidade: O(1)
 */
int queue_pop(Queue *q)
{
    if (!q->front)
        return -1;
    QueueNode *tmp = q->front;
    int data = tmp->data;
    q->front = tmp->next;
    if (!q->front)
        q->rear = NULL;
    free(tmp);
    q->size--;
    return data;
}

/**
 * queue_empty — verifica se fila está vazia
 * Complexidade: O(1)
 */
int queue_empty(Queue *q) { return q->size == 0; }

/**
 * queue_free — libera todos os nós e a fila
 * Complexidade: O(n), n = tamanho da fila
 */
void queue_free(Queue *q)
{
    while (!queue_empty(q))
        queue_pop(q);
    free(q);
}

/* ============================================================
 *  MIN-HEAP — Fila de prioridade para Dijkstra
 * ============================================================ */

/**
 * heap_create — cria heap de capacidade máxima
 * Complexidade: O(1) para alocação
 */
MinHeap *heap_create(int capacity)
{
    MinHeap *h = (MinHeap *)malloc(sizeof(MinHeap));
    if (!h)
    {
        fprintf(stderr, "FATAL: malloc falhou em %s\n", __func__);
        exit(1);
    } /* P04 */
    h->items = (HeapItem *)malloc(sizeof(HeapItem) * capacity);
    if (!h->items)
    {
        fprintf(stderr, "FATAL: malloc falhou em %s\n", __func__);
        exit(1);
    } /* P04 */
    h->size = 0;
    h->capacity = capacity;
    return h;
}

static void heap_swap(HeapItem *a, HeapItem *b)
{
    HeapItem tmp = *a;
    *a = *b;
    *b = tmp;
}

/**
 * heap_push — insere (vértice, distância) no heap e rebalanceia
 * Complexidade: O(log n) — percorre até raiz (altura = log n)
 */
void heap_push(MinHeap *h, int vertex, int dist)
{
    if (h->size >= h->capacity)
        return;
    h->items[h->size] = (HeapItem){vertex, dist};
    int i = h->size++;
    while (i > 0)
    {
        int parent = (i - 1) / 2;
        if (h->items[parent].dist > h->items[i].dist)
        {
            heap_swap(&h->items[parent], &h->items[i]);
            i = parent;
        }
        else
            break;
    }
}

/**
 * heap_pop — remove e retorna elemento de mínima distância (raiz)
 * Complexidade: O(log n) — percorre de raiz até folha (heapify-down)
 */
HeapItem heap_pop(MinHeap *h)
{
    HeapItem top = h->items[0];
    h->items[0] = h->items[--h->size];
    int i = 0;
    while (1)
    {
        int smallest = i;
        int l = 2 * i + 1, r = 2 * i + 2;
        if (l < h->size && h->items[l].dist < h->items[smallest].dist)
            smallest = l;
        if (r < h->size && h->items[r].dist < h->items[smallest].dist)
            smallest = r;
        if (smallest != i)
        {
            heap_swap(&h->items[i], &h->items[smallest]);
            i = smallest;
        }
        else
            break;
    }
    return top;
}

/**
 * heap_empty — verifica se heap está vazio
 * Complexidade: O(1)
 */
int heap_empty(MinHeap *h) { return h->size == 0; }

/**
 * heap_free — libera heap e elementos
 * Complexidade: O(1) — libera apenas estrutura, já está em array estático
 */
void heap_free(MinHeap *h)
{
    free(h->items);
    free(h);
}

/* ============================================================
 *  BFS — Busca em Largura (IA do Pinky)
 * ============================================================ */

/**
 * bfs — Busca em Largura a partir de src                          [RF07]
 * Usado pela IA de Pinky.
 * Complexidade: O(V + E)
 */
void bfs(Graph *g, int src, int *dist, int *prev)
{ /* RF07: Pinky usa BFS */
    int n = g->num_vertices;
    for (int i = 0; i < n; i++)
    {
        dist[i] = INF;
        prev[i] = -1;
    }
    dist[src] = 0;

    Queue *q = queue_create();
    queue_push(q, src);

    while (!queue_empty(q))
    {
        int u = queue_pop(q);
        AdjNode *adj = g->adj_list[u];
        while (adj)
        {
            int v = adj->vertex;
            if (dist[v] == INF)
            {
                dist[v] = dist[u] + 1;
                prev[v] = u;
                queue_push(q, v);
            }
            adj = adj->next;
        }
    }
    queue_free(q);
}

/* ============================================================
 *  DFS — Busca em Profundidade (IA do Inky)
 * ============================================================ */

static int dfs_found;

static void dfs_helper(Graph *g, int cur, int dst, int *visited, int *path, int *path_len)
{
    if (dfs_found)
        return;
    visited[cur] = 1;
    path[(*path_len)++] = cur;

    if (cur == dst)
    {
        dfs_found = 1;
        return;
    }

    AdjNode *adj = g->adj_list[cur];
    while (adj && !dfs_found)
    {
        if (!visited[adj->vertex])
        {
            dfs_helper(g, adj->vertex, dst, visited, path, path_len);
        }
        adj = adj->next;
    }

    if (!dfs_found)
        (*path_len)--;
}

/**
 * dfs — Busca em Profundidade de src até dst                      [RF07]
 * Usado pela IA de Inky (caminho não-ótimo intencional).
 * Complexidade: O(V + E)
 */
void dfs(Graph *g, int src, int dst, int *visited, int *path, int *path_len)
{ /* RF07: Inky usa DFS */
    int n = g->num_vertices;
    for (int i = 0; i < n; i++)
        visited[i] = 0;
    *path_len = 0;
    dfs_found = 0;
    dfs_helper(g, src, dst, visited, path, path_len);
}

/* ============================================================
 *  DIJKSTRA — Caminho mais curto (IA do Blinky)
 * ============================================================ */

/**
 * dijkstra — Caminho mínimo com min-heap                          [RF07]
 * Usado pela IA de Blinky e para calcular distâncias pós power-up.
 * Complexidade: O((V + E) log V)
 */
void dijkstra(Graph *g, int src, int *dist, int *prev, int *visited)
{ /* RF07: Blinky usa Dijkstra */
    int n = g->num_vertices;
    memset(visited, 0, n * sizeof(int));
    for (int i = 0; i < n; i++)
    {
        dist[i] = INF;
        prev[i] = -1;
    }
    dist[src] = 0;

    MinHeap *h = heap_create(n);
    heap_push(h, src, 0);

    while (!heap_empty(h))
    {
        HeapItem top = heap_pop(h);
        int u = top.vertex;
        if (visited[u])
            continue;
        visited[u] = 1;

        AdjNode *adj = g->adj_list[u];
        while (adj)
        {
            int v = adj->vertex;
            int w = adj->weight;
            if (!visited[v] && dist[u] + w < dist[v])
            {
                dist[v] = dist[u] + w;
                prev[v] = u;
                heap_push(h, v, dist[v]);
            }
            adj = adj->next;
        }
    }

    heap_free(h);
}

/* ============================================================
 *  ALGORITMOS DE ORDENACAO
 * ============================================================ */

/* ============================================================
 *  ALGORITMOS DE ORDENACAO
 * ============================================================ */

/**
 * bubble_sort — ordenação por bolha (decrescente)                [RF06]
 * Complexidade: O(n²) pior/médio, O(n) melhor (array já ordenado)
 */
void bubble_sort(int *arr, int n)
{
    for (int i = 0; i < n - 1; i++)
    {
        int swapped = 0;
        for (int j = 0; j < n - i - 1; j++)
        {
            if (arr[j] < arr[j + 1])
            { /* Decrescente */
                int tmp = arr[j];
                arr[j] = arr[j + 1];
                arr[j + 1] = tmp;
                swapped = 1;
            }
        }
        if (!swapped)
            break;
    }
}

/**
 * selection_sort — ordenação por seleção (decrescente)           [RF06]
 * Complexidade: O(n²) sempre
 */
void selection_sort(int *arr, int n)
{
    for (int i = 0; i < n - 1; i++)
    {
        int max_idx = i;
        for (int j = i + 1; j < n; j++)
        {
            if (arr[j] > arr[max_idx])
                max_idx = j;
        }
        if (max_idx != i)
        {
            int tmp = arr[i];
            arr[i] = arr[max_idx];
            arr[max_idx] = tmp;
        }
    }
}

/**
 * insertion_sort — ordenação por inserção (decrescente)          [RF06]
 * Complexidade: O(n²) pior, O(n) melhor (quase ordenado)
 */
void insertion_sort(int *arr, int n)
{
    for (int i = 1; i < n; i++)
    {
        int key = arr[i], j = i - 1;
        while (j >= 0 && arr[j] < key)
        { /* Decrescente */
            arr[j + 1] = arr[j];
            j--;
        }
        arr[j + 1] = key;
    }
}

/**
 * shell_sort — ordenação Shell com gap n/2 (decrescente)         [RF06]
 * Complexidade: O(n log² n) aproximado
 */
void shell_sort(int *arr, int n)
{
    for (int gap = n / 2; gap > 0; gap /= 2)
    {
        for (int i = gap; i < n; i++)
        {
            int temp = arr[i], j;
            for (j = i; j >= gap && arr[j - gap] < temp; j -= gap)
                arr[j] = arr[j - gap];
            arr[j] = temp;
        }
    }
}

static void merge(int *arr, int l, int m, int r)
{
    int n1 = m - l + 1, n2 = r - m;
    int *L = (int *)malloc(n1 * sizeof(int));
    int *R = (int *)malloc(n2 * sizeof(int));
    for (int i = 0; i < n1; i++)
        L[i] = arr[l + i];
    for (int i = 0; i < n2; i++)
        R[i] = arr[m + 1 + i];

    int i = 0, j = 0, k = l;
    while (i < n1 && j < n2)
    {
        if (L[i] >= R[j])
            arr[k++] = L[i++]; /* Decrescente */
        else
            arr[k++] = R[j++];
    }
    while (i < n1)
        arr[k++] = L[i++];
    while (j < n2)
        arr[k++] = R[j++];
    free(L);
    free(R);
}

static void merge_sort_helper(int *arr, int l, int r)
{
    if (l < r)
    {
        int m = l + (r - l) / 2;
        merge_sort_helper(arr, l, m);
        merge_sort_helper(arr, m + 1, r);
        merge(arr, l, m, r);
    }
}

/**
 * merge_sort — ordenação por mesclagem (decrescente)             [RF06]
 * Complexidade: O(n log n) sempre
 */
void merge_sort(int *arr, int n)
{
    if (n > 1)
        merge_sort_helper(arr, 0, n - 1);
}

static int qs_partition(int *arr, int low, int high)
{
    int pivot = arr[high];
    int i = low - 1;
    for (int j = low; j < high; j++)
    {
        if (arr[j] >= pivot)
        { /* Decrescente */
            i++;
            int tmp = arr[i];
            arr[i] = arr[j];
            arr[j] = tmp;
        }
    }
    int tmp = arr[i + 1];
    arr[i + 1] = arr[high];
    arr[high] = tmp;
    return i + 1;
}

/**
 * quick_sort — ordenação rápida com pivô no último elemento       [RF06]
 * Complexidade: O(n log n) médio, O(n²) pior caso
 */
void quick_sort(int *arr, int low, int high)
{
    if (low < high)
    {
        int pi = qs_partition(arr, low, high);
        quick_sort(arr, low, pi - 1);
        quick_sort(arr, pi + 1, high);
    }
}

static void heapify_max(int *arr, int n, int i)
{
    int largest = i;
    int l = 2 * i + 1, r = 2 * i + 2;
    if (l < n && arr[l] < arr[largest])
        largest = l; /* Min-heap para decrescente */
    if (r < n && arr[r] < arr[largest])
        largest = r;
    if (largest != i)
    {
        int tmp = arr[i];
        arr[i] = arr[largest];
        arr[largest] = tmp;
        heapify_max(arr, n, largest);
    }
}

/**
 * heap_sort — ordenação por heap (min-heap para saída decrescente)[RF06]
 * Complexidade: O(n log n) sempre
 */
void heap_sort(int *arr, int n)
{
    for (int i = n / 2 - 1; i >= 0; i--)
        heapify_max(arr, n, i);
    for (int i = n - 1; i > 0; i--)
    {
        int tmp = arr[0];
        arr[0] = arr[i];
        arr[i] = tmp;
        heapify_max(arr, i, 0);
    }
}

/* ============================================================
 *  MODEL CORE — Inicializacao e logica do jogo
 * ============================================================ */

/**
 * model_init — inicializa modelo do jogo (estados, árvores, grafo)
 * Complexidade: O(n) onde n = inserções iniciais na BST/AVL (é constante pequeno)
 * P01: carrega scores persistidos do arquivo binário
 */
void model_init(GameModel *m)
{
    memset(m, 0, sizeof(GameModel));
    m->lives = START_LIVES;
    m->level = 1;
    m->state = STATE_MENU;
    m->running = 1;
    m->score_tree = NULL;
    m->powerup_tree = NULL;
    m->maze_graph = NULL;
    m->score_history_count = 0;
    m->bonus_timer = 0;
    m->bonus_points = 0;
    m->bonus_x = 0;
    m->bonus_y = 0;
    m->menu_selected = 0;
    m->map_selected = 0;
    m->splash_shown = 0;
    m->debug_mode = 0;   /* M06/P05 */
    m->name_entered = 0; /* P02 */

    /* P01: tenta carregar scores do arquivo; usa defaults se não existir */
    m->score_tree = bst_load(SCORES_FILE);
    if (!m->score_tree)
    {
        m->score_tree = bst_insert(m->score_tree, 10000, "ACE");
        m->score_tree = bst_insert(m->score_tree, 8000, "BOB");
        m->score_tree = bst_insert(m->score_tree, 6000, "CAT");
        m->score_tree = bst_insert(m->score_tree, 4000, "DAN");
        m->score_tree = bst_insert(m->score_tree, 2000, "EVE");
    }

    /* Power-ups iniciais na AVL — inserção em ordem 1,2,3,4 dispara rotações RF04 */
    avl_reset_rotation_counts();                         /* RF04: zera contadores para demonstrar rotações desta sessão */
    m->powerup_tree = avl_insert(m->powerup_tree, 1, 0); /* Speed boost */
    m->powerup_tree = avl_insert(m->powerup_tree, 2, 0); /* Double points — dispara rot. simples */
    m->powerup_tree = avl_insert(m->powerup_tree, 3, 0); /* Extra time  — dispara rot. simples */
    m->powerup_tree = avl_insert(m->powerup_tree, 4, 0); /* Ghost freeze */
}

/**
 * model_load_map — carrega mapa, reconstrói grafo, posiciona entidades
 * Complexidade: O(V + E) pela construção do grafo
 */
void model_load_map(GameModel *m)
{
    m->pellets_left = 0;
    m->total_pellets = 0;

    for (int y = 0; y < MAP_H; y++)
    {
        for (int x = 0; x < MAP_W; x++)
        {
            char c = raw_map[y][x];
            switch (c)
            {
            case '#':
                m->grid[y][x] = TILE_WALL;
                break;
            case '.':
                m->grid[y][x] = TILE_PELLET;
                m->pellets_left++;
                m->total_pellets++;
                break;
            case 'o':
                m->grid[y][x] = TILE_POWER;
                m->pellets_left++;
                m->total_pellets++;
                break;
            case '-':
                m->grid[y][x] = TILE_DOOR;
                break;
            case 'T':
                m->grid[y][x] = TILE_TUNNEL;
                break;
            case 'G':
                m->grid[y][x] = TILE_EMPTY;
                break;
            default:
                m->grid[y][x] = TILE_EMPTY;
                break;
            }
        }
    }
    model_apply_map_variant(m);
    model_recount_pellets(m);

    /* Pac-Man */
    m->pacman = (Entity){14, 23, 0, 0, 14, 23};

    /* Fantasmas */
    m->ghosts[0].e = (Entity){14, 11, -1, 0, 14, 11};
    m->ghosts[0].symbol = 'B';
    m->ghosts[0].vulnerable = 0;
    m->ghosts[0].eaten = 0;
    m->ghosts[0].in_house = 0;
    m->ghosts[0].release_timer = 0;

    m->ghosts[1].e = (Entity){13, 14, 0, -1, 13, 14};
    m->ghosts[1].symbol = 'P';
    m->ghosts[1].vulnerable = 0;
    m->ghosts[1].eaten = 0;
    m->ghosts[1].in_house = 1;
    m->ghosts[1].release_timer = 30;

    m->ghosts[2].e = (Entity){14, 14, 0, -1, 14, 14};
    m->ghosts[2].symbol = 'I';
    m->ghosts[2].vulnerable = 0;
    m->ghosts[2].eaten = 0;
    m->ghosts[2].in_house = 1;
    m->ghosts[2].release_timer = 60;

    m->ghosts[3].e = (Entity){15, 14, 0, -1, 15, 14};
    m->ghosts[3].symbol = 'C';
    m->ghosts[3].vulnerable = 0;
    m->ghosts[3].eaten = 0;
    m->ghosts[3].in_house = 1;
    m->ghosts[3].release_timer = 90;

    m->desired_dx = m->desired_dy = 0;
    m->current_dx = m->current_dy = 0;
    m->power_timer = 0;
    m->ghost_eat_combo = 0;
    m->frame_count = 0;
    m->ready_timer = 25;

    /* Constroi o grafo do labirinto */
    if (m->maze_graph)
        graph_free(m->maze_graph);
    m->maze_graph = graph_create(MAP_W * MAP_H);
    graph_build_from_map(m->maze_graph, m->grid);
}

/**
 * model_is_walkable — verifica se célula é transitável (não-parede)
 * Complexidade: O(1) — acesso direto ao array grid
 */
int model_is_walkable(GameModel *m, int x, int y, int for_ghost)
{
    if (x < 0 || x >= MAP_W)
    {
        if (y == TUNNEL_ROW)
            return 1;
        return 0;
    }
    if (y < 0 || y >= MAP_H)
        return 0;
    if (m->grid[y][x] == TILE_WALL)
        return 0;
    if (!for_ghost && m->grid[y][x] == TILE_DOOR)
        return 0;
    return 1;
}

/**
 * wrap_entity — aplica wrap de tunel ao Pac-Man/fantasma
 * Complexidade: O(1)
 */
static void wrap_entity(Entity *e)
{
    if (e->x < 0)
        e->x = MAP_W - 1;
    if (e->x >= MAP_W)
        e->x = 0;
}

/**
 * model_reset_positions — restaura posições iniciais de Pac-Man e fantasmas
 * Complexidade: O(1) — apenas 4 fantasmas + 1 Pac-Man
 */
void model_reset_positions(GameModel *m)
{
    m->pacman.x = m->pacman.start_x;
    m->pacman.y = m->pacman.start_y;
    m->current_dx = m->current_dy = 0;
    m->desired_dx = m->desired_dy = 0;

    m->ghosts[0].e = (Entity){14, 11, -1, 0, 14, 11};
    m->ghosts[1].e = (Entity){13, 14, 0, -1, 13, 14};
    m->ghosts[2].e = (Entity){14, 14, 0, -1, 14, 14};
    m->ghosts[3].e = (Entity){15, 14, 0, -1, 15, 14};

    for (int i = 0; i < GHOSTS; i++)
    {
        m->ghosts[i].vulnerable = 0;
        m->ghosts[i].eaten = 0;
        m->ghosts[i].in_house = (i > 0);
        m->ghosts[i].release_timer = i * 30;
    }
    m->ghosts[0].release_timer = 0;
    m->ghosts[0].in_house = 0;

    m->power_timer = 0;
    m->ghost_eat_combo = 0;
    m->ready_timer = 25;
}

void model_move_pacman(GameModel *m)
{
    if (model_is_walkable(m, m->pacman.x + m->desired_dx, m->pacman.y + m->desired_dy, 0))
    {
        m->current_dx = m->desired_dx;
        m->current_dy = m->desired_dy;
    }

    if (model_is_walkable(m, m->pacman.x + m->current_dx, m->pacman.y + m->current_dy, 0))
    {
        m->pacman.x += m->current_dx;
        m->pacman.y += m->current_dy;
        wrap_entity(&m->pacman);
    }

    if (m->grid[m->pacman.y][m->pacman.x] == TILE_PELLET)
    {
        m->grid[m->pacman.y][m->pacman.x] = TILE_EMPTY;
        m->score += 10;
        m->pellets_left--;

        /* Registra score no historico para sorting demos */
        if (m->score_history_count < MAX_SCORES)
            m->score_history[m->score_history_count++] = m->score;
    }
    else if (m->grid[m->pacman.y][m->pacman.x] == TILE_POWER)
    {
        m->grid[m->pacman.y][m->pacman.x] = TILE_EMPTY;
        m->score += 50;
        m->pellets_left--;
        m->power_timer = POWER_TIME;
        m->ghost_eat_combo = 0;

        for (int i = 0; i < GHOSTS; i++)
        {
            if (!m->ghosts[i].in_house)
                m->ghosts[i].vulnerable = 1;
        }

        /* Usa Dijkstra para calcular distancia de cada fantasma vulneravel */
        int pacman_vertex = model_coord_to_vertex(m->pacman.x, m->pacman.y);
        dijkstra(m->maze_graph, pacman_vertex, m->dijkstra_dist, m->dijkstra_prev, m->search_visited);

        /* Coleta power-up na AVL (incrementa quantidade) com peso de distancia */
        int pu_type = (rand() % 4) + 1;
        for (int i = 0; i < GHOSTS; i++)
        {
            if (m->ghosts[i].vulnerable)
            {
                int ghost_vertex = model_coord_to_vertex(m->ghosts[i].e.x, m->ghosts[i].e.y);
                int dist = m->dijkstra_dist[ghost_vertex];
                m->powerup_tree = avl_insert(m->powerup_tree, pu_type + i, dist / 10);
            }
        }
    }

    if (m->score > m->high_score)
        m->high_score = m->score;
}

/* Usa os algoritmos de grafo para decidir a direcao dos fantasmas */
static void ghost_get_next_dir(GameModel *m, int ghost_idx, int tx, int ty, int *out_dx, int *out_dy)
{
    Ghost *g = &m->ghosts[ghost_idx];
    int src = model_coord_to_vertex(g->e.x, g->e.y);
    int dst = model_coord_to_vertex(tx, ty);
    int next_vertex = -1;

    if (src == dst)
    {
        *out_dx = 0;
        *out_dy = 0;
        return;
    }

    if (ghost_idx == 0 && !g->vulnerable)
    {
        /* BLINKY: usa Dijkstra */
        dijkstra(m->maze_graph, src, m->dijkstra_dist, m->dijkstra_prev, m->search_visited);
        int cur = dst;
        while (cur != -1 && m->dijkstra_prev[cur] != src && m->dijkstra_prev[cur] != -1)
            cur = m->dijkstra_prev[cur];
        if (cur != -1 && m->dijkstra_prev[cur] == src)
            next_vertex = cur;
    }
    else if (ghost_idx == 1 && !g->vulnerable)
    {
        /* PINKY: usa BFS */
        bfs(m->maze_graph, src, m->bfs_dist, m->bfs_prev);
        int cur = dst;
        while (cur != -1 && m->bfs_prev[cur] != src && m->bfs_prev[cur] != -1)
            cur = m->bfs_prev[cur];
        if (cur != -1 && m->bfs_prev[cur] == src)
            next_vertex = cur;
    }
    else if (ghost_idx == 2 && !g->vulnerable)
    {
        /* INKY: usa DFS — dá um caminho válido qualquer, propositalmente menos eficiente que BFS/Dijkstra para comparar algoritmos */
        int *visited = calloc(MAP_W * MAP_H, sizeof(int));
        dfs(m->maze_graph, src, dst, visited, m->dfs_path, &m->dfs_path_len);
        free(visited);
        if (m->dfs_path_len >= 2)
            next_vertex = m->dfs_path[1];
    }

    if (next_vertex >= 0)
    {
        int nx, ny;
        model_vertex_to_coord(next_vertex, &nx, &ny);
        *out_dx = nx - g->e.x;
        *out_dy = ny - g->e.y;

        /* Corrige wrap do tunel */
        if (*out_dx > 1)
            *out_dx = -1;
        if (*out_dx < -1)
            *out_dx = 1;
        return;
    }

    /* Fallback: Manhattan simples (Clyde e vulneraveis) */
    int dirs[4][2] = {{0, -1}, {-1, 0}, {0, 1}, {1, 0}};
    int best_d = g->vulnerable ? -1 : INF;
    *out_dx = g->e.dx;
    *out_dy = g->e.dy;

    for (int i = 0; i < 4; i++)
    {
        int dx = dirs[i][0], dy = dirs[i][1];
        if (dx == -g->e.dx && dy == -g->e.dy)
            continue;
        int nx = g->e.x + dx, ny = g->e.y + dy;
        if (!model_is_walkable(m, nx, ny, 1))
            continue;
        int dist = manhattan((nx + MAP_W) % MAP_W, ny, tx, ty);

        if (!g->vulnerable && dist < best_d)
        {
            best_d = dist;
            *out_dx = dx;
            *out_dy = dy;
        }
        else if (g->vulnerable && dist > best_d)
        {
            best_d = dist;
            *out_dx = dx;
            *out_dy = dy;
        }
    }

    /* Fallback final */
    if (!model_is_walkable(m, g->e.x + *out_dx, g->e.y + *out_dy, 1))
    {
        for (int i = 0; i < 4; i++)
        {
            if (model_is_walkable(m, g->e.x + dirs[i][0], g->e.y + dirs[i][1], 1))
            {
                *out_dx = dirs[i][0];
                *out_dy = dirs[i][1];
                break;
            }
        }
    }
}

/**
 * model_move_ghosts — atualiza posição dos 4 fantasmas com IAs diferentes
 * Blinky: Dijkstra O(V+E log V), Pinky: BFS O(V+E), Inky: DFS O(V+E), Clyde: Manhattan O(1)
 * Shell sort nos fantasmas O(1) para 4 elementos
 * Complexidade total: O(V + E log V) por frame (dominado por Dijkstra)
 */
void model_move_ghosts(GameModel *m)
{
    /* Shell sort nos fantasmas por distancia ao Pac-Man (para prioridade de update) */
    int order[GHOSTS] = {0, 1, 2, 3};
    int dists[GHOSTS];
    for (int i = 0; i < GHOSTS; i++)
        dists[i] = manhattan(m->ghosts[i].e.x, m->ghosts[i].e.y, m->pacman.x, m->pacman.y);

    /* Shell sort por distancia */
    for (int gap = GHOSTS / 2; gap > 0; gap /= 2)
    {
        for (int i = gap; i < GHOSTS; i++)
        {
            int tmp_o = order[i], tmp_d = dists[i], j;
            for (j = i; j >= gap && dists[j - gap] > tmp_d; j -= gap)
            {
                order[j] = order[j - gap];
                dists[j] = dists[j - gap];
            }
            order[j] = tmp_o;
            dists[j] = tmp_d;
        }
    }

    for (int idx = 0; idx < GHOSTS; idx++)
    {
        int i = order[idx];
        Ghost *g = &m->ghosts[i];

        /* Fantasma na ghost house: espera timer */
        if (g->in_house)
        {
            if (g->release_timer > 0)
            {
                g->release_timer--;
                continue;
            }
            /* Sai da ghost house */
            g->e.x = 14;
            g->e.y = 11;
            g->e.dx = (rand() % 2) ? 1 : -1;
            g->e.dy = 0;
            g->in_house = 0;
            continue;
        }

        /* Vulneraveis se movem mais devagar */
        if (g->vulnerable && m->frame_count % 2 != 0)
            continue;

        int tx = m->pacman.x, ty = m->pacman.y;

        /* Targeting diferenciado */
        switch (i)
        {
        case 0:
            break; /* Blinky: direto */
        case 1:    /* Pinky: 4 tiles a frente */
            tx += m->current_dx * 4;
            ty += m->current_dy * 4;
            break;
        case 2: /* Inky: reflexo de Blinky */
            tx = m->pacman.x + m->current_dx * 2;
            ty = m->pacman.y + m->current_dy * 2;
            tx = 2 * tx - m->ghosts[0].e.x;
            ty = 2 * ty - m->ghosts[0].e.y;
            break;
        case 3: /* Clyde: foge se perto */
            if (manhattan(g->e.x, g->e.y, m->pacman.x, m->pacman.y) < 8)
            {
                tx = 0;
                ty = MAP_H - 1;
            }
            break;
        }

        if (tx < 0)
            tx = 0;
        if (tx >= MAP_W)
            tx = MAP_W - 1;
        if (ty < 0)
            ty = 0;
        if (ty >= MAP_H)
            ty = MAP_H - 1;

        int ndx, ndy;
        ghost_get_next_dir(m, i, tx, ty, &ndx, &ndy);
        g->e.dx = ndx;
        g->e.dy = ndy;

        if (model_is_walkable(m, g->e.x + g->e.dx, g->e.y + g->e.dy, 1))
        {
            g->e.x += g->e.dx;
            g->e.y += g->e.dy;
            wrap_entity(&g->e);
        }
    }
}

/**
 * model_check_collisions — verifica colisão Pac-Man/fantasmas e aplica efeitos
 * Complexidade: O(GHOSTS) = O(1) — apenas 4 fantasmas
 */
int model_check_collisions(GameModel *m)
{
    for (int i = 0; i < GHOSTS; i++)
    {
        if (m->ghosts[i].e.x == m->pacman.x && m->ghosts[i].e.y == m->pacman.y)
        {
            if (m->ghosts[i].vulnerable)
            {
                m->ghost_eat_combo++;
                m->score += 200 * m->ghost_eat_combo;
                if (m->score > m->high_score)
                    m->high_score = m->score;

                m->ghosts[i].e.x = m->ghosts[i].e.start_x;
                m->ghosts[i].e.y = m->ghosts[i].e.start_y;
                m->ghosts[i].vulnerable = 0;
                m->ghosts[i].eaten = 1;
                m->ghosts[i].in_house = 1;
                m->ghosts[i].release_timer = 15;

                /* Usa Dijkstra para calcular o caminho mais rápido de volta pra casa */
                int ghost_home = model_coord_to_vertex(m->ghosts[i].e.start_x, m->ghosts[i].e.start_y);
                dijkstra(m->maze_graph, ghost_home, m->dijkstra_dist, m->dijkstra_prev, m->search_visited);

                return 200 * m->ghost_eat_combo; /* Retorna bonus para exibir */
            }
            else
            {
                m->lives--;
                if (m->lives <= 0)
                {
                    m->state = STATE_GAMEOVER;
                    m->name_entered = 0; /* P02: reset para coletar nome */

                    /* Remove score mais baixo se BST ficou grande */
                    if (bst_count(m->score_tree) > 10)
                    {
                        BSTNode *mn = bst_min(m->score_tree);
                        if (mn)
                            m->score_tree = bst_remove(m->score_tree, mn->score);
                    }
                }
                else
                {
                    m->state = STATE_DYING;
                    m->death_anim = 0;
                }
                return -1;
            }
        }
    }
    return 0;
}

/**
 * model_free — libera toda lógica do jogo (BST, AVL, Grafo)
 * P01: persiste scores antes de liberar
 * Complexidade: O(n + V + E) onde n = nós em BST/AVL, V+E = vértices/arestas do grafo
 */
void model_free(GameModel *m)
{
    bst_save(m->score_tree, SCORES_FILE); /* P01: persiste scores antes de liberar */
    bst_free(m->score_tree);
    avl_free(m->powerup_tree);
    if (m->maze_graph)
        graph_free(m->maze_graph);
    m->score_tree = NULL;
    m->powerup_tree = NULL;
    m->maze_graph = NULL;
}
