#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include "analise_topologica.h"

typedef struct {
    int u;
    No* cursor_lista;
    int cursor_matriz;
    int filhos;
} FrameDFS;

ResultadoTarjan identificar_articulacoes_tarjan(const Grafo* g, MetricasExecucao* m, bool verboso) {
    ResultadoTarjan res = {0, 0, {-1,-1,-1,-1,-1}, {0,0,0,0,0}};
    if (!g || g->num_vertices == 0) return res;

    double t_ini = tempo_atual_ms();

    int V = g->num_vertices;
    bool* visitado = (bool*)calloc((size_t)V, sizeof(bool));
    bool* eh_articulacao = (bool*)calloc((size_t)V, sizeof(bool));
    int* disc = (int*)malloc((size_t)V * sizeof(int));
    int* low = (int*)malloc((size_t)V * sizeof(int));
    int* pai = (int*)malloc((size_t)V * sizeof(int));
    FrameDFS* pilha = (FrameDFS*)malloc((size_t)V * sizeof(FrameDFS));

    size_t mem_aux = (size_t)V * (2 * sizeof(bool) + 3 * sizeof(int) + sizeof(FrameDFS));
    if (m) {
        m->mem_tarjan_aux_bytes = mem_aux;
        atualizar_pico_memoria(m, mem_aux);
    }

    if (!visitado || !eh_articulacao || !disc || !low || !pai || !pilha) {
        free(visitado); free(eh_articulacao); free(disc);
        free(low); free(pai); free(pilha);
        return res;
    }

    for (int i = 0; i < V; i++) {
        disc[i] = 0;
        low[i] = 0;
        pai[i] = -1;
    }

    int tempo = 0;
    size_t Vs = (size_t)V;

    for (int raiz = 0; raiz < V; raiz++) {
        if (visitado[raiz]) continue;
        res.componentes_conexas++;

        int topo = 0;
        visitado[raiz] = true;
        disc[raiz] = low[raiz] = ++tempo;
        pilha[topo++] = (FrameDFS){
            raiz,
            (g->tipo == ESTRUTURA_LISTA) ? g->listas_adj[raiz] : NULL,
            0,
            0
        };

        while (topo > 0) {
            FrameDFS* atual = &pilha[topo - 1];
            int u = atual->u;
            int proximo_v = -1;

            if (g->tipo == ESTRUTURA_LISTA) {
                while (atual->cursor_lista != NULL) {
                    int cand = atual->cursor_lista->destino;
                    atual->cursor_lista = atual->cursor_lista->proximo;
                    if (!visitado[cand]) {
                        proximo_v = cand;
                        break;
                    } else if (cand != pai[u]) {
                        if (disc[cand] < low[u]) low[u] = disc[cand];
                    }
                }
            } else {
                while (atual->cursor_matriz < V) {
                    int cand = atual->cursor_matriz++;
                    if (g->matriz_adj[(size_t)u * Vs + (size_t)cand] > 0) {
                        if (!visitado[cand]) {
                            proximo_v = cand;
                            break;
                        } else if (cand != pai[u]) {
                            if (disc[cand] < low[u]) low[u] = disc[cand];
                        }
                    }
                }
            }

            if (proximo_v != -1) {
                atual->filhos++;
                pai[proximo_v] = u;
                visitado[proximo_v] = true;
                disc[proximo_v] = low[proximo_v] = ++tempo;
                pilha[topo++] = (FrameDFS){
                    proximo_v,
                    (g->tipo == ESTRUTURA_LISTA) ? g->listas_adj[proximo_v] : NULL,
                    0,
                    0
                };
            } else {
                FrameDFS concluido = pilha[--topo];
                int p = pai[concluido.u];
                if (p != -1) {
                    if (low[concluido.u] < low[p]) low[p] = low[concluido.u];
                    if (pai[p] != -1 && low[concluido.u] >= disc[p]) {
                        eh_articulacao[p] = true;
                    }
                } else {
                    if (concluido.filhos > 1) {
                        eh_articulacao[concluido.u] = true;
                    }
                }
            }
        }
    }

    for (int i = 0; i < V; i++) {
        if (eh_articulacao[i]) {
            res.total_articulacoes++;
            /* Mantem top 5 articulacoes por grau para relatorio de criticidade */
            int g_i = g->grau[i];
            for (int k = 0; k < 5; k++) {
                if (g_i > res.top_roteadores_grau[k]) {
                    for (int j = 4; j > k; j--) {
                        res.top_roteadores_grau[j] = res.top_roteadores_grau[j - 1];
                        res.top_roteadores_idx[j] = res.top_roteadores_idx[j - 1];
                    }
                    res.top_roteadores_grau[k] = g_i;
                    res.top_roteadores_idx[k] = i;
                    break;
                }
            }
        }
    }

    double t_fim = tempo_atual_ms();
    if (m) m->tempo_tarjan_ms = t_fim - t_ini;

    if (verboso) {
        printf("\n--- FASE I: VERTICES DE ARTICULACAO (TARJAN DFS) ---\n");
        printf("Componentes conexas : %d\n", res.componentes_conexas);
        printf("Roteadores criticos : %d / %d (%.2f%%)\n",
               res.total_articulacoes, V, (100.0 * res.total_articulacoes) / V);
        printf("Top roteadores criticos (maior grau):\n");
        for (int k = 0; k < 5 && res.top_roteadores_idx[k] != -1; k++) {
            int idx = res.top_roteadores_idx[k];
            printf("  %d) ID SNAP: %d (idx=%d) | Grau: %d\n",
                   k + 1, g->id_original[idx], idx, res.top_roteadores_grau[k]);
        }
    }

    free(visitado);
    free(eh_articulacao);
    free(disc);
    free(low);
    free(pai);
    free(pilha);
    return res;
}

static int analisar_componentes_pos_ataque(const Grafo* g, int ignorar_idx,
                                           int* maior_comp_out,
                                           int* ids_isolados, int max_isolados,
                                           int* total_isolados_out) {
    int V = g->num_vertices;
    bool* visitado = (bool*)calloc((size_t)V, sizeof(bool));
    int* fila = (int*)malloc((size_t)V * sizeof(int));
    int* comp_id = (int*)malloc((size_t)V * sizeof(int));
    int comps = 0, maior = 0, id_maior = -1;
    size_t Vs = (size_t)V;

    for (int i = 0; i < V; i++) comp_id[i] = -1;

    for (int i = 0; i < V; i++) {
        if (i == ignorar_idx || visitado[i]) continue;
        int c_atual = comps++;
        int f = 0, t = 0, tam = 0;
        visitado[i] = true;
        comp_id[i] = c_atual;
        fila[t++] = i;

        while (f < t) {
            int u = fila[f++];
            tam++;
            if (g->tipo == ESTRUTURA_LISTA) {
                for (No* no = g->listas_adj[u]; no != NULL; no = no->proximo) {
                    int v = no->destino;
                    if (v != ignorar_idx && !visitado[v]) {
                        visitado[v] = true;
                        comp_id[v] = c_atual;
                        fila[t++] = v;
                    }
                }
            } else {
                for (int v = 0; v < V; v++) {
                    if (v != ignorar_idx && !visitado[v] &&
                        g->matriz_adj[(size_t)u * Vs + (size_t)v] > 0) {
                        visitado[v] = true;
                        comp_id[v] = c_atual;
                        fila[t++] = v;
                    }
                }
            }
        }
        if (tam > maior) {
            maior = tam;
            id_maior = c_atual;
        }
    }

    /* Se estamos simulando a queda de um no, coleta os vizinhos diretos que ficaram fora da maior componente */
    if (ignorar_idx >= 0 && ids_isolados && total_isolados_out) {
        int qtd_iso = 0;
        for (int i = 0; i < V; i++) {
            if (i != ignorar_idx && comp_id[i] != id_maior) {
                /* Verifica se estava na componente principal antes ou mostra amostra dos isolados */
                if (qtd_iso < max_isolados) {
                    ids_isolados[qtd_iso] = g->id_original[i];
                }
                qtd_iso++;
            }
        }
        *total_isolados_out = qtd_iso;
    }

    free(visitado);
    free(fila);
    free(comp_id);
    if (maior_comp_out) *maior_comp_out = maior;
    return comps;
}

void simular_ataque_roteador(const Grafo* g, int id_snap_atacado) {
    if (!g) return;
    int idx = buscar_indice_por_id_original(g, id_snap_atacado);
    if (idx < 0) {
        printf("[AVISO] Roteador SNAP ID %d nao encontrado nesta instancia.\n", id_snap_atacado);
        return;
    }

    int maior_antes = 0, maior_depois = 0, total_fora_principal = 0;
    int amostra_isolados[10];

    int comps_antes = analisar_componentes_pos_ataque(g, -1, &maior_antes, NULL, 0, NULL);
    int comps_depois = analisar_componentes_pos_ataque(g, idx, &maior_depois,
                                                       amostra_isolados, 10, &total_fora_principal);

    int nos_isolados = (maior_antes - 1) - maior_depois;
    if (nos_isolados < 0) nos_isolados = 0;

    printf("\n--- FASE I: SIMULACAO DE ATAQUE DDoS / QUEDA DE ROTEADOR ---\n");
    printf("Alvo               : Roteador ID SNAP %d (grau=%d)\n", id_snap_atacado, g->grau[idx]);
    printf("Componentes antes  : %d (maior componente: %d roteadores)\n", comps_antes, maior_antes);
    printf("Componentes depois : %d (maior componente: %d roteadores)\n", comps_depois, maior_depois);
    printf("Impacto direto     : %d roteadores desconectados da componente principal\n", nos_isolados);

    if (comps_depois > comps_antes) {
        printf("Status             : PONTO CRITICO (ARTICULACAO CONFIRMADA)\n");
        /* Lista os vizinhos do alvo que ficaram ilhados em novas componentes */
        printf("Roteadores ilhados : ");
        int exibidos = 0;
        if (g->tipo == ESTRUTURA_LISTA) {
            for (No* no = g->listas_adj[idx]; no != NULL && exibidos < 10; no = no->proximo) {
                int viz = no->destino;
                if (g->grau[viz] == 1) {
                    printf("ID %d ", g->id_original[viz]);
                    exibidos++;
                }
            }
        }
        if (exibidos == 0) {
            for (int i = 0; i < total_fora_principal && i < 10; i++) {
                printf("ID %d ", amostra_isolados[i]);
            }
        }
        printf("\n");
    } else {
        printf("Status             : Rede manteve redundancia na componente.\n");
    }
}