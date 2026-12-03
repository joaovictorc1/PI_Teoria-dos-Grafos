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

ResultadoTarjan identificar_articulacoes_tarjan(
    const Grafo* g,
    MetricasExecucao* m,
    bool verboso
) {
    ResultadoTarjan res = {
        0, 0,
        {-1, -1, -1, -1, -1},
        {0, 0, 0, 0, 0}
    };

    if (!g || g->num_vertices <= 0) return res;

    double t_ini = tempo_atual_ms();

    int V = g->num_vertices;

    bool* visitado = (bool*)calloc((size_t)V, sizeof(bool));
    bool* eh_articulacao = (bool*)calloc((size_t)V, sizeof(bool));
    int* disc = (int*)malloc((size_t)V * sizeof(int));
    int* low = (int*)malloc((size_t)V * sizeof(int));
    int* pai = (int*)malloc((size_t)V * sizeof(int));
    FrameDFS* pilha = (FrameDFS*)malloc((size_t)V * sizeof(FrameDFS));

    size_t mem_aux = (size_t)V *
        (2 * sizeof(bool) + 3 * sizeof(int) + sizeof(FrameDFS));

    if (m) {
        m->mem_tarjan_aux_bytes = mem_aux;
        atualizar_pico_memoria(m, mem_aux);
    }

    if (!visitado || !eh_articulacao || !disc ||
        !low || !pai || !pilha) {

        free(visitado);
        free(eh_articulacao);
        free(disc);
        free(low);
        free(pai);
        free(pilha);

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
            (g->tipo == ESTRUTURA_LISTA)
                ? g->listas_adj[raiz] : NULL,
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

                    atual->cursor_lista =
                        atual->cursor_lista->proximo;

                    if (!visitado[cand]) {
                        proximo_v = cand;
                        break;
                    } else if (cand != pai[u]) {
                        if (disc[cand] < low[u]) {
                            low[u] = disc[cand];
                        }
                    }
                }

            } else {

                while (atual->cursor_matriz < V) {
                    int cand = atual->cursor_matriz++;

                    if (g->matriz_adj[
                        (size_t)u * Vs + (size_t)cand
                    ] > 0) {

                        if (!visitado[cand]) {
                            proximo_v = cand;
                            break;
                        } else if (cand != pai[u]) {
                            if (disc[cand] < low[u]) {
                                low[u] = disc[cand];
                            }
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
                    (g->tipo == ESTRUTURA_LISTA)
                        ? g->listas_adj[proximo_v] : NULL,
                    0,
                    0
                };

            } else {

                FrameDFS concluido = pilha[--topo];

                int p = pai[concluido.u];

                if (p != -1) {

                    if (low[concluido.u] < low[p]) {
                        low[p] = low[concluido.u];
                    }

                    if (pai[p] != -1 &&
                        low[concluido.u] >= disc[p]) {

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

            int grau_i = g->grau[i];

            for (int k = 0; k < 5; k++) {

                if (grau_i > res.top_roteadores_grau[k]) {

                    for (int j = 4; j > k; j--) {
                        res.top_roteadores_grau[j] =
                            res.top_roteadores_grau[j - 1];

                        res.top_roteadores_idx[j] =
                            res.top_roteadores_idx[j - 1];
                    }

                    res.top_roteadores_grau[k] = grau_i;
                    res.top_roteadores_idx[k] = i;

                    break;
                }
            }
        }
    }

    double t_fim = tempo_atual_ms();

    if (m) {
        m->tempo_tarjan_ms = t_fim - t_ini;
    }

    if (verboso) {

        printf("\n--- FASE I: VERTICES DE ARTICULACAO (TARJAN DFS) ---\n");

        printf("Componentes conexas : %d\n",
               res.componentes_conexas);

        printf("Roteadores criticos : %d / %d (%.2f%%)\n",
               res.total_articulacoes,
               V,
               (100.0 * res.total_articulacoes) / V);

        printf("Top roteadores criticos (maior grau):\n");

        for (int k = 0;
             k < 5 && res.top_roteadores_idx[k] != -1;
             k++) {

            int idx = res.top_roteadores_idx[k];

            printf("  %d) ID SNAP: %d (idx=%d) | Grau: %d\n",
                   k + 1,
                   g->id_original[idx],
                   idx,
                   res.top_roteadores_grau[k]);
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

static int mapear_componentes(
    const Grafo* g,
    int ignorar_idx,
    int* comp_out
) {
    int V = g->num_vertices;

    bool* visitado = (bool*)calloc((size_t)V, sizeof(bool));
    int* fila = (int*)malloc((size_t)V * sizeof(int));

    if (!visitado || !fila) {
        free(visitado);
        free(fila);
        return -1;
    }

    for (int i = 0; i < V; i++) {
        comp_out[i] = -1;
    }

    int comps = 0;
    size_t Vs = (size_t)V;

    for (int i = 0; i < V; i++) {

        if (i == ignorar_idx || visitado[i]) {
            continue;
        }

        int id_c = comps++;

        int f = 0;
        int t = 0;

        visitado[i] = true;
        comp_out[i] = id_c;
        fila[t++] = i;

        while (f < t) {

            int u = fila[f++];

            if (g->tipo == ESTRUTURA_LISTA) {

                for (No* no = g->listas_adj[u];
                     no != NULL;
                     no = no->proximo) {

                    int v = no->destino;

                    if (v != ignorar_idx && !visitado[v]) {

                        visitado[v] = true;
                        comp_out[v] = id_c;
                        fila[t++] = v;
                    }
                }

            } else {

                for (int v = 0; v < V; v++) {

                    if (v != ignorar_idx &&
                        !visitado[v] &&
                        g->matriz_adj[
                            (size_t)u * Vs + (size_t)v
                        ] > 0) {

                        visitado[v] = true;
                        comp_out[v] = id_c;
                        fila[t++] = v;
                    }
                }
            }
        }
    }

    free(visitado);
    free(fila);

    return comps;
}

ResultadoAtaque simular_ataque_roteador(
    const Grafo* g,
    int id_snap_atacado,
    bool verboso
) {
    ResultadoAtaque res = {0};

    if (!g || g->num_vertices <= 0) {
        return res;
    }

    int idx = buscar_indice_por_id_original(g, id_snap_atacado);

    if (idx < 0) {

        if (verboso) {
            printf(
                "[AVISO] Roteador SNAP ID %d nao encontrado nesta instancia.\n",
                id_snap_atacado
            );
        }

        return res;
    }

    res.alvo_encontrado = true;

    int V = g->num_vertices;

    int* comp_antes =
        (int*)malloc((size_t)V * sizeof(int));

    int* comp_depois =
        (int*)malloc((size_t)V * sizeof(int));

    if (!comp_antes || !comp_depois) {

        free(comp_antes);
        free(comp_depois);

        return res;
    }

    int c_antes = mapear_componentes(
        g,
        -1,
        comp_antes
    );

    int c_depois = mapear_componentes(
        g,
        idx,
        comp_depois
    );

    if (c_antes < 0 || c_depois < 0) {

        free(comp_antes);
        free(comp_depois);

        return res;
    }

    res.componentes_antes = c_antes;
    res.componentes_depois = c_depois;

    int comp_alvo = comp_antes[idx];

    int tam_comp_alvo = 0;

    for (int i = 0; i < V; i++) {

        if (comp_antes[i] == comp_alvo) {
            tam_comp_alvo++;
        }
    }

    res.tamanho_comp_original = tam_comp_alvo;

    int* contagem_subcomp = (int*)calloc(
        (size_t)(c_depois > 0 ? c_depois : 1),
        sizeof(int)
    );

    if (!contagem_subcomp) {

        free(comp_antes);
        free(comp_depois);

        return res;
    }

    int maior_sub = 0;
    int id_maior_sub = -1;

    for (int i = 0; i < V; i++) {

        if (i != idx &&
            comp_antes[i] == comp_alvo &&
            comp_depois[i] >= 0) {

            int sc = comp_depois[i];

            contagem_subcomp[sc]++;

            if (contagem_subcomp[sc] > maior_sub) {

                maior_sub = contagem_subcomp[sc];
                id_maior_sub = sc;
            }
        }
    }

    res.maior_subcomp_restante = maior_sub;

    int restantes_comp_alvo = tam_comp_alvo - 1;

    res.vertices_desconectados_da_comp =
        (restantes_comp_alvo > maior_sub)
            ? (restantes_comp_alvo - maior_sub)
            : 0;

    res.eh_articulacao = (c_depois > c_antes);

    if (verboso) {

        printf("\n--- FASE I: SIMULACAO DE INDISPONIBILIDADE DE ROTEADOR ---\n");

        printf("Alvo analisado          : Roteador ID SNAP %d (grau=%d)\n",
               id_snap_atacado,
               g->grau[idx]);

        printf("Componente do alvo      : %d roteadores (de %d componentes totais)\n",
               tam_comp_alvo,
               c_antes);

        printf("Componentes pos-queda   : %d (maior subcomponente restante: %d roteadores)\n",
               c_depois,
               maior_sub);

        printf("Impacto na sub-rede     : %d roteadores isolados da sub-rede principal do alvo\n",
               res.vertices_desconectados_da_comp);

        if (res.eh_articulacao) {

            printf("Status                  : PONTO CRITICO (ARTICULACAO CONFIRMADA)\n");

            printf("Amostra de ilhados      : ");

            int mostrados = 0;

            for (int i = 0; i < V && mostrados < 10; i++) {

                if (i != idx &&
                    comp_antes[i] == comp_alvo &&
                    comp_depois[i] != id_maior_sub) {

                    printf("ID %d ", g->id_original[i]);
                    mostrados++;
                }
            }

            printf("\n");

        } else {

            printf("Status                  : REDUNDANCIA PRESERVADA (Nao particiona a rede)\n");
        }
    }

    /*
     * A simulacao so e considerada concluida depois
     * de todas as alocacoes e calculos terminarem.
     */
    res.sucesso = true;

    free(contagem_subcomp);
    free(comp_antes);
    free(comp_depois);

    return res;
}