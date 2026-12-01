#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "otimizacao.h"

static int buscar_raiz(int i, int* pai) {
    while (pai[i] != i) {
        pai[i] = pai[pai[i]]; /* Path halving iterativo: sem risco de estouro de pilha */
        i = pai[i];
    }
    return i;
}

static void unir_conjuntos(int i, int j, int* pai, int* rank) {
    int ri = buscar_raiz(i, pai);
    int rj = buscar_raiz(j, pai);
    if (ri == rj) return;
    if (rank[ri] < rank[rj]) pai[ri] = rj;
    else if (rank[ri] > rank[rj]) pai[rj] = ri;
    else {
        pai[rj] = ri;
        rank[ri]++;
    }
}

static int comparar_arestas_peso(const void* a, const void* b) {
    const Aresta* ea = (const Aresta*)a;
    const Aresta* eb = (const Aresta*)b;
    return (ea->peso > eb->peso) - (ea->peso < eb->peso);
}

ResultadoKruskal projetar_backbone_kruskal(const Grafo* g, MetricasExecucao* m, bool verboso) {
    ResultadoKruskal res = {0, 0};
    if (!g || g->num_arestas == 0) return res;

    double t_ini = tempo_atual_ms();

    int num_arestas = 0;
    Aresta* todas_arestas = extrair_arestas_unicas(g, &num_arestas);
    int V = g->num_vertices;
    int* pai = (int*)malloc((size_t)V * sizeof(int));
    int* rank = (int*)calloc((size_t)V, sizeof(int));

    size_t mem_aux = (size_t)num_arestas * sizeof(Aresta) + 2 * (size_t)V * sizeof(int);
    if (m) {
        m->mem_kruskal_aux_bytes = mem_aux;
        atualizar_pico_memoria(m, mem_aux);
    }

    if (!todas_arestas || !pai || !rank) {
        free(todas_arestas); free(pai); free(rank);
        return res;
    }

    for (int i = 0; i < V; i++) pai[i] = i;

    qsort(todas_arestas, (size_t)num_arestas, sizeof(Aresta), comparar_arestas_peso);

    for (int i = 0; i < num_arestas; i++) {
        int u = todas_arestas[i].origem;
        int v = todas_arestas[i].destino;
        if (buscar_raiz(u, pai) != buscar_raiz(v, pai)) {
            unir_conjuntos(u, v, pai, rank);
            res.custo_total += todas_arestas[i].peso;
            res.arestas_mst++;
        }
    }

    double t_fim = tempo_atual_ms();
    if (m) m->tempo_kruskal_ms = t_fim - t_ini;

    if (verboso) {
        printf("\n--- FASE II: PROJETO DE BACKBONE (KRUSKAL AGM/FGM) ---\n");
        printf("Conexoes no backbone : %d\n", res.arestas_mst);
        printf("Custo total de fibra : %ld u.m.\n", res.custo_total);
    }

    free(todas_arestas);
    free(pai);
    free(rank);
    return res;
}

static bool validar_cobertura_firewalls(const Grafo* g, const bool* firewall_instalado) {
    int V = g->num_vertices;
    if (g->tipo == ESTRUTURA_LISTA) {
        for (int u = 0; u < V; u++) {
            for (No* temp = g->listas_adj[u]; temp != NULL; temp = temp->proximo) {
                int v = temp->destino;
                if (!firewall_instalado[u] && !firewall_instalado[v]) return false;
            }
        }
    } else {
        size_t Vs = (size_t)V;
        for (int u = 0; u < V; u++) {
            for (int v = u + 1; v < V; v++) {
                if (g->matriz_adj[(size_t)u * Vs + (size_t)v] > 0 &&
                    !firewall_instalado[u] && !firewall_instalado[v]) {
                    return false;
                }
            }
        }
    }
    return true;
}

int alocar_firewalls_guloso(const Grafo* g, MetricasExecucao* m, bool verboso) {
    if (!g || g->num_vertices == 0) return 0;

    double t_ini = tempo_atual_ms();

    int V = g->num_vertices;
    bool* firewall_instalado = (bool*)calloc((size_t)V, sizeof(bool));
    int* grau_atual = (int*)malloc((size_t)V * sizeof(int));

    size_t mem_aux = (size_t)V * (sizeof(bool) + sizeof(int));
    if (m) {
        m->mem_vc_aux_bytes = mem_aux;
        atualizar_pico_memoria(m, mem_aux);
    }

    if (!firewall_instalado || !grau_atual) {
        free(firewall_instalado); free(grau_atual);
        return 0;
    }

    memcpy(grau_atual, g->grau, (size_t)V * sizeof(int));

    int total_firewalls = 0;
    size_t Vs = (size_t)V;

    while (1) {
        int maior_grau = 0;
        int escolhido = -1;

        for (int i = 0; i < V; i++) {
            if (!firewall_instalado[i] && grau_atual[i] > maior_grau) {
                maior_grau = grau_atual[i];
                escolhido = i;
            }
        }

        if (escolhido == -1 || maior_grau == 0) break;

        firewall_instalado[escolhido] = true;
        total_firewalls++;
        grau_atual[escolhido] = 0;

        if (g->tipo == ESTRUTURA_LISTA) {
            for (No* temp = g->listas_adj[escolhido]; temp != NULL; temp = temp->proximo) {
                int viz = temp->destino;
                if (!firewall_instalado[viz] && grau_atual[viz] > 0) {
                    grau_atual[viz]--;
                }
            }
        } else {
            for (int viz = 0; viz < V; viz++) {
                if (g->matriz_adj[(size_t)escolhido * Vs + (size_t)viz] > 0 &&
                    !firewall_instalado[viz] && grau_atual[viz] > 0) {
                    grau_atual[viz]--;
                }
            }
        }
    }

    bool ok = validar_cobertura_firewalls(g, firewall_instalado);

    double t_fim = tempo_atual_ms();
    if (m) m->tempo_vc_guloso_ms = t_fim - t_ini;

    if (verboso) {
        printf("\n--- FASE II: ALOCACAO DE FIREWALLS (COBERTURA DE VERTICES GULOSA) ---\n");
        printf("Firewalls necessarios : %d / %d roteadores (%.2f%%)\n",
               total_firewalls, V, (100.0 * total_firewalls) / V);
        printf("Validacao cobertura   : %s\n", ok ? "OK (100% das arestas cobertas)" : "FALHA");
    }

    free(firewall_instalado);
    free(grau_atual);
    return total_firewalls;
}

static void vc_branch_and_bound(const Aresta* arestas, int num_arestas, int idx_aresta,
                                bool* coberto, int atual, int* melhor) {
    if (atual >= *melhor) return;

    while (idx_aresta < num_arestas) {
        int u = arestas[idx_aresta].origem;
        int v = arestas[idx_aresta].destino;
        if (!coberto[u] && !coberto[v]) break;
        idx_aresta++;
    }

    if (idx_aresta == num_arestas) {
        *melhor = atual;
        return;
    }

    int u = arestas[idx_aresta].origem;
    int v = arestas[idx_aresta].destino;

    coberto[u] = true;
    vc_branch_and_bound(arestas, num_arestas, idx_aresta + 1, coberto, atual + 1, melhor);
    coberto[u] = false;

    coberto[v] = true;
    vc_branch_and_bound(arestas, num_arestas, idx_aresta + 1, coberto, atual + 1, melhor);
    coberto[v] = false;
}

int alocar_firewalls_exato(const Grafo* g, MetricasExecucao* m, bool verboso) {
    if (!g || g->num_vertices > 25) {
        if (verboso) {
            printf("[INFO] Cobertura de VerticesExato ignorado (restrito a N <= 25 devido a O(2^k)).\n");
        }
        return -1;
    }

    double t_ini = tempo_atual_ms();
    int num_arestas = 0;
    Aresta* arestas = extrair_arestas_unicas(g, &num_arestas);
    bool* coberto = (bool*)calloc((size_t)g->num_vertices, sizeof(bool));
    int melhor = g->num_vertices;

    if (arestas && coberto) {
        vc_branch_and_bound(arestas, num_arestas, 0, coberto, 0, &melhor);
    }

    double t_fim = tempo_atual_ms();
    if (m) m->tempo_vc_exato_ms = t_fim - t_ini;

    if (verboso) {
        printf("\n--- FASE II: COBERTURA DE VERTICES EXATO (INSTANCIA PEQUENA N <= 25) ---\n");
        printf("Solucao otima exata   : %d firewalls\n", melhor);
    }

    free(arestas);
    free(coberto);
    return melhor;
}