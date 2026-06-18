/*
 * ============================================================
 *  test/test.c — Suite de testes PASS/FAIL                [P07]
 *  Valida: BST (insert/search/remove 3 casos/height/count)
 *          AVL (insert/rotações/height/balance)
 *          7 Sorts (tamanhos 0,1,10,100)
 *          BFS e Dijkstra (grafo simples 3 nós)
 * ============================================================
 */

#include "../pacman.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* ---- Contadores globais ---- */
static int g_passed = 0;
static int g_failed = 0;

/* ---- Macro de verificação ---- */
#define CHECK(cond, name) \
    do { \
        if (cond) { \
            printf("  [PASS] %s\n", name); \
            g_passed++; \
        } else { \
            printf("  [FAIL] %s\n", name); \
            g_failed++; \
        } \
    } while(0)

#define CHECK_EQ(got, expected, name) \
    do { \
        if ((got) == (expected)) { \
            printf("  [PASS] %s\n", name); \
            g_passed++; \
        } else { \
            printf("  [FAIL] %s  (esperado=%d  obtido=%d)\n", \
                   name, (int)(expected), (int)(got)); \
            g_failed++; \
        } \
    } while(0)

/* ============================================================
 *  Testes BST
 * ============================================================ */
static void test_bst(void) {
    printf("\n── BST ──────────────────────────────────────\n");

    BSTNode *root = NULL;

    /* insert */
    root = bst_insert(root, 50, "A");
    root = bst_insert(root, 30, "B");
    root = bst_insert(root, 70, "C");
    root = bst_insert(root, 20, "D");
    root = bst_insert(root, 40, "E");
    CHECK_EQ(bst_count(root), 5, "bst_count após 5 inserções");
    CHECK_EQ(bst_height(root), 3, "bst_height = 3");

    /* search — encontrado */
    BSTNode *found = bst_search(root, 30);
    CHECK(found != NULL && strcmp(found->name, "B") == 0, "bst_search score=30 → B");

    /* search — não encontrado */
    CHECK(bst_search(root, 999) == NULL, "bst_search score=999 → NULL");

    /* min / max */
    CHECK(bst_min(root) != NULL && bst_min(root)->score == 20, "bst_min = 20");
    CHECK(bst_max(root) != NULL && bst_max(root)->score == 70, "bst_max = 70");

    /* RF02 caso 1: remove folha (20) */
    root = bst_remove(root, 20);
    CHECK(bst_search(root, 20) == NULL, "RF02 caso1: remove folha (20)");
    CHECK_EQ(bst_count(root), 4, "bst_count após remover folha = 4");

    /* RF02 caso 2: remove nó com 1 filho — insere 35 filho de 40, depois remove 40 */
    root = bst_insert(root, 35, "F");
    root = bst_remove(root, 40);  /* 40 tem 1 filho (35) */
    CHECK(bst_search(root, 40) == NULL, "RF02 caso2: remove nó 1 filho (40)");
    CHECK(bst_search(root, 35) != NULL, "RF02 caso2: filho (35) permanece");

    /* RF02 caso 3: remove raiz (50) que tem 2 filhos */
    root = bst_remove(root, 50);
    CHECK(bst_search(root, 50) == NULL, "RF02 caso3: remove 2 filhos (50)");
    CHECK_EQ(bst_count(root), 3, "bst_count após remover raiz = 3");

    /* inorder reverso */
    int arr[10]; char names[10][16]; int cnt = 0;
    bst_inorder_rev(root, arr, names, &cnt, 10);
    CHECK(cnt == 3 && arr[0] >= arr[1], "bst_inorder_rev decrescente");

    /* bst_print_ascii — não deve crashar */
    char buf[20][128]; int lines = 0;
    bst_print_ascii(root, buf, &lines, 20);
    CHECK(lines > 0, "bst_print_ascii produz ao menos 1 linha");

    /* BST vazia */
    bst_print_ascii(NULL, buf, &lines, 20);
    CHECK(lines == 1, "bst_print_ascii BST vazia produz 1 linha");

    bst_free(root);
}

/* ============================================================
 *  Testes AVL
 * ============================================================ */
static void test_avl(void) {
    printf("\n── AVL ──────────────────────────────────────\n");

    avl_reset_rotation_counts();
    AVLNode *root = NULL;

    /* Inserção em ordem crescente → dispara rotações LL/RR */
    root = avl_insert(root, 10, 0);
    root = avl_insert(root, 20, 0);
    root = avl_insert(root, 30, 0);  /* dispara rotação simples esquerda */

    int rs, rd;
    avl_get_rotation_counts(&rs, &rd);
    CHECK(rs > 0, "RF04: rotação simples disparada após inserção LL/RR");

    /* Altura deve ser ≤ 2 para 3 nós */
    CHECK(avl_height(root) <= 2, "AVL altura ≤ 2 para 3 nós");

    /* Fator de balanço da raiz ∈ {-1, 0, 1} */
    int bf = avl_balance_factor(root);
    CHECK(bf >= -1 && bf <= 1, "avl_balance_factor raiz ∈ {-1,0,1}");

    /* Inserção LR — dispara rotação dupla */
    avl_reset_rotation_counts();
    AVLNode *r2 = NULL;
    r2 = avl_insert(r2, 30, 0);
    r2 = avl_insert(r2, 10, 0);
    r2 = avl_insert(r2, 20, 0);  /* LR → rotação dupla */
    avl_get_rotation_counts(&rs, &rd);
    CHECK(rd > 0, "RF04: rotação dupla (LR) disparada");

    /* 10 inserções: altura ≤ ceil(1.44 * log2(11)) ≈ 5 */
    AVLNode *r3 = NULL;
    for (int i = 1; i <= 10; i++) r3 = avl_insert(r3, i, 0);
    CHECK(avl_height(r3) <= 5, "AVL 10 nós: altura ≤ 5");

    /* Remoção: count diminui */
    r3 = avl_remove(r3, 5);
    CHECK(avl_balance_factor(r3) >= -1 && avl_balance_factor(r3) <= 1,
          "AVL balanço mantido após remoção");

    avl_free(root); avl_free(r2); avl_free(r3);
}

/* ============================================================
 *  Auxiliar: verifica se array está em ordem não-crescente
 * ============================================================ */
static int is_sorted_desc(int *arr, int n) {
    for (int i = 0; i < n - 1; i++)
        if (arr[i] < arr[i+1]) return 0;
    return 1;
}

static void fill_random(int *arr, int n) {
    for (int i = 0; i < n; i++) arr[i] = rand() % 1000;
}

/* ============================================================
 *  Testes Sorts
 * ============================================================ */
static void test_sorts(void) {
    printf("\n── 7 SORTS ──────────────────────────────────\n");

    srand(42);
    int sizes[] = {0, 1, 10, 100};
    const char *names[] = {"Bubble","Selection","Insertion","Shell","Merge","Quick","Heap"};

    for (int si = 0; si < 4; si++) {
        int n = sizes[si];
        int *base = (int *)malloc((n + 1) * sizeof(int));
        fill_random(base, n);

        /* cópias para cada sort */
        int *a = (int *)malloc((n+1)*sizeof(int));
        int *b = (int *)malloc((n+1)*sizeof(int));
        int *c = (int *)malloc((n+1)*sizeof(int));
        int *d = (int *)malloc((n+1)*sizeof(int));
        int *e = (int *)malloc((n+1)*sizeof(int));
        int *f = (int *)malloc((n+1)*sizeof(int));
        int *g = (int *)malloc((n+1)*sizeof(int));

        memcpy(a, base, n*sizeof(int));
        memcpy(b, base, n*sizeof(int));
        memcpy(c, base, n*sizeof(int));
        memcpy(d, base, n*sizeof(int));
        memcpy(e, base, n*sizeof(int));
        memcpy(f, base, n*sizeof(int));
        memcpy(g, base, n*sizeof(int));

        bubble_sort(a, n);
        selection_sort(b, n);
        insertion_sort(c, n);
        shell_sort(d, n);
        merge_sort(e, n);
        if (n > 0) quick_sort(f, 0, n-1); else quick_sort(f, 0, 0);
        heap_sort(g, n);

        char label[64];

#define TEST_SORT(arr, idx) \
        snprintf(label, sizeof(label), "%s n=%d", names[idx], n); \
        CHECK(n <= 1 || is_sorted_desc(arr, n), label);

        TEST_SORT(a, 0)
        TEST_SORT(b, 1)
        TEST_SORT(c, 2)
        TEST_SORT(d, 3)
        TEST_SORT(e, 4)
        TEST_SORT(f, 5)
        TEST_SORT(g, 6)

        /* todos produzem o mesmo resultado (para n>1) */
        if (n > 1) {
            int same = 1;
            for (int i = 0; i < n; i++)
                if (a[i] != b[i] || b[i] != c[i] || c[i] != d[i] ||
                    d[i] != e[i] || e[i] != f[i] || f[i] != g[i])
                    { same = 0; break; }
            snprintf(label, sizeof(label), "Todos sorts concordam n=%d", n);
            CHECK(same, label);
        }

        free(base); free(a); free(b); free(c); free(d); free(e); free(f); free(g);
    }
}

/* ============================================================
 *  Testes BFS e Dijkstra
 * ============================================================ */
static void test_graph(void) {
    printf("\n── BFS / DIJKSTRA ───────────────────────────\n");

    /* Grafo de 3 nós em linha: 0 -1- 1 -1- 2 */
    Graph *g = graph_create(3);
    graph_add_edge(g, 0, 1, 1);
    graph_add_edge(g, 1, 0, 1);
    graph_add_edge(g, 1, 2, 1);
    graph_add_edge(g, 2, 1, 1);

    /* BFS de 0 */
    int dist_bfs[3], prev_bfs[3];
    bfs(g, 0, dist_bfs, prev_bfs);
    CHECK_EQ(dist_bfs[0], 0,   "BFS dist[0]=0");
    CHECK_EQ(dist_bfs[1], 1,   "BFS dist[1]=1");
    CHECK_EQ(dist_bfs[2], 2,   "BFS dist[2]=2");

    /* Dijkstra de 0 */
    int dist_dij[3], prev_dij[3], vis_dij[3];
    dijkstra(g, 0, dist_dij, prev_dij, vis_dij);
    CHECK_EQ(dist_dij[0], 0,   "Dijkstra dist[0]=0");
    CHECK_EQ(dist_dij[1], 1,   "Dijkstra dist[1]=1");
    CHECK_EQ(dist_dij[2], 2,   "Dijkstra dist[2]=2");

    /* RF05: verifica que aresta 0→1 existe em ambas as representações */
    CHECK(graph_has_edge_list(g, 0, 1),   "RF05: aresta 0→1 na lista");
    CHECK(graph_has_edge_matrix(g, 0, 1), "RF05: aresta 0→1 na matriz");
    CHECK(!graph_has_edge_list(g, 0, 2),  "RF05: aresta 0→2 ausente na lista");

    /* Grafo com pesos distintos: 0 -3- 1 -2- 2 */
    Graph *gw = graph_create(3);
    graph_add_edge(gw, 0, 1, 3);
    graph_add_edge(gw, 1, 0, 3);
    graph_add_edge(gw, 1, 2, 2);
    graph_add_edge(gw, 2, 1, 2);

    int dw[3], pw[3], vw[3];
    dijkstra(gw, 0, dw, pw, vw);
    CHECK_EQ(dw[2], 5, "Dijkstra pesos: dist[2]=3+2=5");

    graph_free(g);
    graph_free(gw);
}

/* ============================================================
 *  main
 * ============================================================ */
int main(void) {
    printf("╔══════════════════════════════════════════╗\n");
    printf("║   PAC-MAN — Suite de Testes [P07]        ║\n");
    printf("╚══════════════════════════════════════════╝\n");

    test_bst();
    test_avl();
    test_sorts();
    test_graph();

    printf("\n══════════════════════════════════════════\n");
    printf("  Resultado: %d/%d testes passaram\n",
           g_passed, g_passed + g_failed);
    if (g_failed == 0)
        printf("  ✓ Todos os testes passaram!\n");
    else
        printf("  ✗ %d teste(s) falharam.\n", g_failed);
    printf("══════════════════════════════════════════\n");

    return g_failed > 0 ? 1 : 0;
}
