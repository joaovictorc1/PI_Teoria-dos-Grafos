#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <limits.h>
#include "grafo.h"

#define LIMITE_MATRIZ_BYTES (512ULL * 1024ULL * 1024ULL)

typedef struct {
    int chave_orig;
    int valor_idx;
    bool ocupado;
} EntradaHash;

typedef struct {
    EntradaHash* tabela;
    size_t capacidade;
    size_t quantidade;
} MapaID;

static bool multiplicar_seguro_size_t(size_t a, size_t b, size_t* resultado) {
    if (a == 0 || b == 0) {
        *resultado = 0;
        return true;
    }
    if (a > SIZE_MAX / b) {
        return false;
    }
    *resultado = a * b;
    return true;
}

static unsigned int hash_int(int x) {
    unsigned int u = (unsigned int)x;
    u = ((u >> 16) ^ u) * 0x45d9f3bu;
    u = ((u >> 16) ^ u) * 0x45d9f3bu;
    u = (u >> 16) ^ u;
    return u;
}

static MapaID* criar_mapa_id(size_t cap_inicial) {
    MapaID* m = (MapaID*)malloc(sizeof(MapaID));
    if (!m) return NULL;
    m->capacidade = cap_inicial;
    m->quantidade = 0;
    m->tabela = (EntradaHash*)calloc(cap_inicial, sizeof(EntradaHash));
    if (!m->tabela) {
        free(m);
        return NULL;
    }
    return m;
}

static void liberar_mapa_id(MapaID* m) {
    if (!m) return;
    free(m->tabela);
    free(m);
}

static bool rehash_mapa(MapaID* m) {
    size_t nova_cap = 0;
    if (!multiplicar_seguro_size_t(m->capacidade, 2, &nova_cap)) return false;

    EntradaHash* nova = (EntradaHash*)calloc(nova_cap, sizeof(EntradaHash));
    if (!nova) return false;

    for (size_t i = 0; i < m->capacidade; i++) {
        if (m->tabela[i].ocupado) {
            size_t pos = hash_int(m->tabela[i].chave_orig) & (nova_cap - 1);
            while (nova[pos].ocupado) pos = (pos + 1) & (nova_cap - 1);
            nova[pos] = m->tabela[i];
        }
    }
    free(m->tabela);
    m->tabela = nova;
    m->capacidade = nova_cap;
    return true;
}

static int obter_ou_inserir_id(MapaID* m, int id_orig, int** lista_orig_ids, size_t* cap_ids) {
    if ((m->quantidade + 1) * 10 >= m->capacidade * 7) {
        if (!rehash_mapa(m)) return -1;
    }

    size_t pos = hash_int(id_orig) & (m->capacidade - 1);
    while (m->tabela[pos].ocupado) {
        if (m->tabela[pos].chave_orig == id_orig) {
            return m->tabela[pos].valor_idx;
        }
        pos = (pos + 1) & (m->capacidade - 1);
    }

    if (m->quantidade >= (size_t)INT_MAX) return -1;
    int novo_idx = (int)m->quantidade;

    if ((size_t)novo_idx >= *cap_ids) {
        size_t nova_cap = 0, bytes_alloc = 0;
        if (!multiplicar_seguro_size_t(*cap_ids, 2, &nova_cap)) return -1;
        if (!multiplicar_seguro_size_t(nova_cap, sizeof(int), &bytes_alloc)) return -1;
        int* tmp = (int*)realloc(*lista_orig_ids, bytes_alloc);
        if (!tmp) return -1;
        *lista_orig_ids = tmp;
        *cap_ids = nova_cap;
    }

    (*lista_orig_ids)[novo_idx] = id_orig;
    m->tabela[pos].chave_orig = id_orig;
    m->tabela[pos].valor_idx = novo_idx;
    m->tabela[pos].ocupado = true;
    m->quantidade++;
    return novo_idx;
}

/* Ordena por origem, destino e peso crescente para manter o menor peso em duplicatas */
static int cmp_arestas_dedup(const void* a, const void* b) {
    const Aresta* ea = (const Aresta*)a;
    const Aresta* eb = (const Aresta*)b;
    if (ea->origem != eb->origem) return (ea->origem > eb->origem) - (ea->origem < eb->origem);
    if (ea->destino != eb->destino) return (ea->destino > eb->destino) - (ea->destino < eb->destino);
    return (ea->peso > eb->peso) - (ea->peso < eb->peso);
}

Grafo* criar_grafo_vazio(TipoEstrutura tipo, int num_vertices, bool permitir_matriz_grande) {
    if (num_vertices <= 0) return NULL;

    size_t V = (size_t)num_vertices;
    size_t bytes_matriz = 0;

    if (tipo == ESTRUTURA_MATRIZ) {
        size_t total_celulas = 0;
        if (!multiplicar_seguro_size_t(V, V, &total_celulas) ||
            !multiplicar_seguro_size_t(total_celulas, sizeof(int), &bytes_matriz)) {
            fprintf(stderr, "[ERRO] Overflow de tamanho ao calcular Matriz %dx%d.\n",
                    num_vertices, num_vertices);
            return NULL;
        }
        if (!permitir_matriz_grande && bytes_matriz > LIMITE_MATRIZ_BYTES) {
            fprintf(stderr,
                    "[ERRO] Matriz para %d vertices requer %.2f MB (acima do limite seguro de %.0f MB).\n",
                    num_vertices, (double)bytes_matriz / (1024.0 * 1024.0),
                    (double)LIMITE_MATRIZ_BYTES / (1024.0 * 1024.0));
            return NULL;
        }
    }

    Grafo* g = (Grafo*)calloc(1, sizeof(Grafo));
    if (!g) return NULL;

    g->tipo = tipo;
    g->num_vertices = num_vertices;
    g->num_arestas = 0;
    g->grau = (int*)calloc(V, sizeof(int));
    g->id_original = (int*)malloc(V * sizeof(int));

    if (!g->grau || !g->id_original) {
        liberar_grafo(g);
        return NULL;
    }

    for (int i = 0; i < num_vertices; i++) {
        g->id_original[i] = i;
    }

    g->bytes_alocados = sizeof(Grafo) + V * sizeof(int) * 2;

    if (tipo == ESTRUTURA_LISTA) {
        g->listas_adj = (No**)calloc(V, sizeof(No*));
        if (!g->listas_adj) {
            liberar_grafo(g);
            return NULL;
        }
        g->bytes_alocados += V * sizeof(No*);
    } else {
        size_t total_celulas = V * V;
        g->matriz_adj = (int*)calloc(total_celulas, sizeof(int));
        if (!g->matriz_adj) {
            fprintf(stderr, "[ERRO] Falha de alocacao (OOM) para Matriz %dx%d (%.2f MB).\n",
                    num_vertices, num_vertices, (double)bytes_matriz / (1024.0 * 1024.0));
            liberar_grafo(g);
            return NULL;
        }
        g->bytes_alocados += bytes_matriz;
    }

    return g;
}

bool inserir_aresta(Grafo* g, int u, int v, int peso) {
    if (!g || u < 0 || v < 0 || u >= g->num_vertices || v >= g->num_vertices || u == v) {
        return false;
    }
    if (peso <= 0) peso = 1;

    if (g->tipo == ESTRUTURA_LISTA) {
        for (No* cur = g->listas_adj[u]; cur != NULL; cur = cur->proximo) {
            if (cur->destino == v) {
                if (peso < cur->peso) cur->peso = peso;
                for (No* rev = g->listas_adj[v]; rev != NULL; rev = rev->proximo) {
                    if (rev->destino == u && peso < rev->peso) rev->peso = peso;
                }
                return true;
            }
        }

        No* n1 = (No*)malloc(sizeof(No));
        No* n2 = (No*)malloc(sizeof(No));
        if (!n1 || !n2) {
            free(n1);
            free(n2);
            return false;
        }
        n1->destino = v;
        n1->peso = peso;
        n1->proximo = g->listas_adj[u];
        g->listas_adj[u] = n1;

        n2->destino = u;
        n2->peso = peso;
        n2->proximo = g->listas_adj[v];
        g->listas_adj[v] = n2;

        g->bytes_alocados += 2 * sizeof(No);
    } else {
        size_t V = (size_t)g->num_vertices;
        int atual = g->matriz_adj[(size_t)u * V + (size_t)v];
        if (atual > 0) {
            if (peso < atual) {
                g->matriz_adj[(size_t)u * V + (size_t)v] = peso;
                g->matriz_adj[(size_t)v * V + (size_t)u] = peso;
            }
            return true;
        }
        g->matriz_adj[(size_t)u * V + (size_t)v] = peso;
        g->matriz_adj[(size_t)v * V + (size_t)u] = peso;
    }

    g->grau[u]++;
    g->grau[v]++;
    g->num_arestas++;
    return true;
}

static int extrair_subgrafo_bfs(int V_total, const Aresta* arestas, int E_total,
                                int N, int* mapa_sub) {
    size_t V = (size_t)V_total;
    size_t E2 = 0;
    if (!multiplicar_seguro_size_t((size_t)E_total, 2, &E2)) return -1;

    int* graus = (int*)calloc(V, sizeof(int));
    int* offsets = (int*)malloc((V + 1) * sizeof(int));
    int* vizinhos = (int*)malloc((E2 > 0 ? E2 : 1) * sizeof(int));
    bool* visitado = (bool*)calloc(V, sizeof(bool));
    int* fila = (int*)malloc(V * sizeof(int));

    if (!graus || !offsets || !vizinhos || !visitado || !fila) {
        free(graus); free(offsets); free(vizinhos); free(visitado); free(fila);
        return -1;
    }

    for (int i = 0; i < E_total; i++) {
        graus[arestas[i].origem]++;
        graus[arestas[i].destino]++;
    }

    int raiz = 0;
    for (int i = 1; i < V_total; i++) {
        if (graus[i] > graus[raiz]) raiz = i;
    }

    offsets[0] = 0;
    for (int i = 0; i < V_total; i++) {
        offsets[i + 1] = offsets[i] + graus[i];
    }

    int* cursor = (int*)malloc(V * sizeof(int));
    if (!cursor) {
        free(graus); free(offsets); free(vizinhos); free(visitado); free(fila);
        return -1;
    }
    memcpy(cursor, offsets, V * sizeof(int));

    for (int i = 0; i < E_total; i++) {
        int u = arestas[i].origem;
        int v = arestas[i].destino;
        vizinhos[cursor[u]++] = v;
        vizinhos[cursor[v]++] = u;
    }

    for (int i = 0; i < V_total; i++) mapa_sub[i] = -1;

    int selecionados = 0;
    for (int start_cand = -1; start_cand < V_total && selecionados < N; start_cand++) {
        int s = (start_cand == -1) ? raiz : start_cand;
        if (visitado[s]) continue;

        int frente = 0, tras = 0;
        visitado[s] = true;
        fila[tras++] = s;
        mapa_sub[s] = selecionados++;

        while (frente < tras && selecionados < N) {
            int u = fila[frente++];
            for (int e = offsets[u]; e < offsets[u + 1] && selecionados < N; e++) {
                int v = vizinhos[e];
                if (!visitado[v]) {
                    visitado[v] = true;
                    fila[tras++] = v;
                    mapa_sub[v] = selecionados++;
                }
            }
        }
    }

    free(cursor);
    free(graus);
    free(offsets);
    free(vizinhos);
    free(visitado);
    free(fila);
    return selecionados;
}

Grafo* carregar_grafo_dataset(const char* nome_arquivo, TipoEstrutura tipo,
                              int max_vertices, bool permitir_matriz_grande) {
    FILE* arquivo = fopen(nome_arquivo, "r");
    if (!arquivo) {
        fprintf(stderr, "[ERRO] Nao foi possivel abrir o dataset: %s\n", nome_arquivo);
        return NULL;
    }

    MapaID* mapa = criar_mapa_id(16384);
    size_t cap_ids = 8192;
    int* ids_orig = (int*)malloc(cap_ids * sizeof(int));
    size_t cap_arestas = 32768;
    size_t num_arestas_brutas = 0;
    Aresta* arestas = (Aresta*)malloc(cap_arestas * sizeof(Aresta));

    if (!mapa || !ids_orig || !arestas) {
        fclose(arquivo);
        liberar_mapa_id(mapa);
        free(ids_orig);
        free(arestas);
        return NULL;
    }

    int vertices_declarados_header = 0;
    char linha[256];

    while (fgets(linha, sizeof(linha), arquivo)) {
        if (linha[0] == '#') {
            int n_hdr = 0;
            if (sscanf(linha, "# Nodes: %d", &n_hdr) == 1 && n_hdr > 0) {
                vertices_declarados_header = n_hdr;
            }
            continue;
        }
        if (linha[0] == '\n' || linha[0] == '\r') continue;

        int u_orig = 0, v_orig = 0, peso = 1;
        int campos = sscanf(linha, "%d %d %d", &u_orig, &v_orig, &peso);
        if (campos < 2) continue;
        if (campos == 2 || peso <= 0) peso = 1;
        if (u_orig == v_orig) continue;

        int u = obter_ou_inserir_id(mapa, u_orig, &ids_orig, &cap_ids);
        int v = obter_ou_inserir_id(mapa, v_orig, &ids_orig, &cap_ids);
        if (u < 0 || v < 0) {
            fclose(arquivo);
            liberar_mapa_id(mapa);
            free(ids_orig);
            free(arestas);
            return NULL;
        }

        if (num_arestas_brutas >= cap_arestas) {
            size_t nova_cap = 0, bytes_alloc = 0;
            if (!multiplicar_seguro_size_t(cap_arestas, 2, &nova_cap) ||
                !multiplicar_seguro_size_t(nova_cap, sizeof(Aresta), &bytes_alloc)) {
                fclose(arquivo);
                liberar_mapa_id(mapa);
                free(ids_orig);
                free(arestas);
                return NULL;
            }
            Aresta* tmp = (Aresta*)realloc(arestas, bytes_alloc);
            if (!tmp) {
                fclose(arquivo);
                liberar_mapa_id(mapa);
                free(ids_orig);
                free(arestas);
                return NULL;
            }
            arestas = tmp;
            cap_arestas = nova_cap;
        }

        if (u < v) {
            arestas[num_arestas_brutas++] = (Aresta){u, v, peso};
        } else {
            arestas[num_arestas_brutas++] = (Aresta){v, u, peso};
        }
    }
    fclose(arquivo);

    /* Preserva vertices isolados declarados no cabecalho SNAP (# Nodes: X) */
    if (vertices_declarados_header > (int)mapa->quantidade) {
        int id_sintetico = -1;
        while ((int)mapa->quantidade < vertices_declarados_header) {
            if (obter_ou_inserir_id(mapa, id_sintetico--, &ids_orig, &cap_ids) < 0) {
                liberar_mapa_id(mapa);
                free(ids_orig);
                free(arestas);
                return NULL;
            }
        }
    }

    int V_total = (int)mapa->quantidade;
    liberar_mapa_id(mapa);

    if (V_total == 0) {
        free(ids_orig);
        free(arestas);
        return NULL;
    }

    if (num_arestas_brutas > 0) {
        qsort(arestas, num_arestas_brutas, sizeof(Aresta), cmp_arestas_dedup);
    }

    int E_unicas = 0;
    for (size_t i = 0; i < num_arestas_brutas; i++) {
        if (E_unicas == 0 ||
            arestas[i].origem != arestas[E_unicas - 1].origem ||
            arestas[i].destino != arestas[E_unicas - 1].destino) {
            arestas[E_unicas++] = arestas[i];
        }
    }

    int V_final = V_total;
    int* mapa_sub = NULL;

    if (max_vertices > 0 && max_vertices < V_total) {
        mapa_sub = (int*)malloc((size_t)V_total * sizeof(int));
        if (!mapa_sub) {
            free(ids_orig);
            free(arestas);
            return NULL;
        }
        V_final = extrair_subgrafo_bfs(V_total, arestas, E_unicas, max_vertices, mapa_sub);
        if (V_final <= 0) {
            free(mapa_sub);
            free(ids_orig);
            free(arestas);
            return NULL;
        }
    }

    Grafo* g = criar_grafo_vazio(tipo, V_final, permitir_matriz_grande);
    if (!g) {
        free(mapa_sub);
        free(ids_orig);
        free(arestas);
        return NULL;
    }

    bool falha_insercao = false;
    if (mapa_sub) {
        for (int i = 0; i < V_total; i++) {
            if (mapa_sub[i] >= 0) {
                g->id_original[mapa_sub[i]] = ids_orig[i];
            }
        }
        for (int i = 0; i < E_unicas; i++) {
            int su = mapa_sub[arestas[i].origem];
            int sv = mapa_sub[arestas[i].destino];
            if (su >= 0 && sv >= 0) {
                if (!inserir_aresta(g, su, sv, arestas[i].peso)) {
                    falha_insercao = true;
                    break;
                }
            }
        }
        free(mapa_sub);
    } else {
        memcpy(g->id_original, ids_orig, (size_t)V_final * sizeof(int));
        for (int i = 0; i < E_unicas; i++) {
            if (!inserir_aresta(g, arestas[i].origem, arestas[i].destino, arestas[i].peso)) {
                falha_insercao = true;
                break;
            }
        }
    }

    free(ids_orig);
    free(arestas);

    if (falha_insercao) {
        fprintf(stderr, "[ERRO] Falha de memoria ao inserir arestas no grafo.\n");
        liberar_grafo(g);
        return NULL;
    }

    return g;
}

void liberar_grafo(Grafo* g) {
    if (!g) return;
    if (g->listas_adj) {
        for (int i = 0; i < g->num_vertices; i++) {
            No* atual = g->listas_adj[i];
            while (atual != NULL) {
                No* prox = atual->proximo;
                free(atual);
                atual = prox;
            }
        }
        free(g->listas_adj);
    }
    free(g->matriz_adj);
    free(g->grau);
    free(g->id_original);
    free(g);
}

int buscar_indice_por_id_original(const Grafo* g, int id_snap) {
    if (!g || !g->id_original) return -1;
    for (int i = 0; i < g->num_vertices; i++) {
        if (g->id_original[i] == id_snap) return i;
    }
    return -1;
}

Aresta* extrair_arestas_unicas(const Grafo* g, int* qtd_out) {
    *qtd_out = 0;
    if (!g || g->num_arestas <= 0) return NULL;

    Aresta* lista = (Aresta*)malloc((size_t)g->num_arestas * sizeof(Aresta));
    if (!lista) return NULL;

    int idx = 0;
    int V = g->num_vertices;

    if (g->tipo == ESTRUTURA_LISTA) {
        for (int u = 0; u < V; u++) {
            No* atual = g->listas_adj[u];
            while (atual != NULL) {
                if (u < atual->destino) {
                    lista[idx++] = (Aresta){u, atual->destino, atual->peso};
                }
                atual = atual->proximo;
            }
        }
    } else {
        size_t Vs = (size_t)V;
        for (int u = 0; u < V; u++) {
            for (int v = u + 1; v < V; v++) {
                int p = g->matriz_adj[(size_t)u * Vs + (size_t)v];
                if (p > 0) {
                    lista[idx++] = (Aresta){u, v, p};
                }
            }
        }
    }

    *qtd_out = idx;
    return lista;
}