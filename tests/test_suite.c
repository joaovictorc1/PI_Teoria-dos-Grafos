#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <assert.h>
#include "grafo.h"
#include "analise_topologica.h"
#include "otimizacao.h"

static void testar_vertice_unico(TipoEstrutura tipo) {
    Grafo* g = criar_grafo_vazio(tipo, 1, false);
    assert(g != NULL);

    ResultadoTarjan t = identificar_articulacoes_tarjan(g, NULL, false);
    assert(t.componentes_conexas == 1);
    assert(t.total_articulacoes == 0);

    ResultadoKruskal k = projetar_backbone_kruskal(g, NULL, false);
    assert(k.eh_agm == true);
    assert(k.arestas_mst == 0);
    assert(k.custo_total == 0);

    ResultadoVC vcg = alocar_firewalls_guloso(g, NULL, false);
    ResultadoVC vce = alocar_firewalls_exato(g, NULL, false);
    assert(vcg.sucesso && vcg.total_firewalls == 0);
    assert(vce.sucesso && vce.total_firewalls == 0);

    liberar_resultado_vc(&vcg);
    liberar_resultado_vc(&vce);
    liberar_grafo(g);
}

static void testar_triangulo_pesos_iguais(TipoEstrutura tipo) {
    Grafo* g = criar_grafo_vazio(tipo, 3, false);
    assert(g != NULL);
    assert(inserir_aresta(g, 0, 1, 10));
    assert(inserir_aresta(g, 1, 2, 10));
    assert(inserir_aresta(g, 2, 0, 10));

    ResultadoKruskal k = projetar_backbone_kruskal(g, NULL, false);
    assert(k.eh_agm == true);
    assert(k.arestas_mst == 2);
    assert(k.custo_total == 20);

    liberar_grafo(g);
}

static void testar_caminho_linear(TipoEstrutura tipo) {
    Grafo* g = criar_grafo_vazio(tipo, 4, false);
    assert(g != NULL);
    assert(inserir_aresta(g, 0, 1, 10));
    assert(inserir_aresta(g, 1, 2, 20));
    assert(inserir_aresta(g, 2, 3, 30));

    ResultadoTarjan t = identificar_articulacoes_tarjan(g, NULL, false);
    assert(t.componentes_conexas == 1);
    assert(t.total_articulacoes == 2);

    ResultadoAtaque atq = simular_ataque_roteador(g, 1, false);
    assert(atq.alvo_encontrado == true);
    assert(atq.sucesso == true);
    assert(atq.eh_articulacao == true);
    assert(atq.componentes_antes == 1);
    assert(atq.componentes_depois == 2);
    assert(atq.vertices_desconectados_da_comp == 1);

    ResultadoKruskal k = projetar_backbone_kruskal(g, NULL, false);
    assert(k.eh_agm == true);
    assert(k.arestas_mst == 3);
    assert(k.custo_total == 60);

    ResultadoVC vcg = alocar_firewalls_guloso(g, NULL, false);
    ResultadoVC vce = alocar_firewalls_exato(g, NULL, false);
    assert(vcg.sucesso && vce.sucesso);
    assert(vce.total_firewalls == 2);
    assert(vcg.total_firewalls >= vce.total_firewalls);

    liberar_resultado_vc(&vcg);
    liberar_resultado_vc(&vce);
    liberar_grafo(g);
}

static void testar_ciclo_fechado(TipoEstrutura tipo) {
    Grafo* g = criar_grafo_vazio(tipo, 4, false);
    assert(g != NULL);
    assert(inserir_aresta(g, 0, 1, 5));
    assert(inserir_aresta(g, 1, 2, 10));
    assert(inserir_aresta(g, 2, 3, 15));
    assert(inserir_aresta(g, 3, 0, 100));

    ResultadoTarjan t = identificar_articulacoes_tarjan(g, NULL, false);
    assert(t.componentes_conexas == 1);
    assert(t.total_articulacoes == 0);

    ResultadoAtaque atq = simular_ataque_roteador(g, 0, false);
    assert(atq.alvo_encontrado == true);
    assert(atq.sucesso == true);
    assert(atq.eh_articulacao == false);
    assert(atq.componentes_depois == 1);
    assert(atq.vertices_desconectados_da_comp == 0);

    ResultadoKruskal k = projetar_backbone_kruskal(g, NULL, false);
    assert(k.eh_agm == true);
    assert(k.arestas_mst == 3);
    assert(k.custo_total == 30);

    liberar_grafo(g);
}

static void testar_estrela(TipoEstrutura tipo) {
    Grafo* g = criar_grafo_vazio(tipo, 5, false);
    assert(g != NULL);
    for (int i = 1; i <= 4; i++) {
        assert(inserir_aresta(g, 0, i, i * 2));
    }

    ResultadoTarjan t = identificar_articulacoes_tarjan(g, NULL, false);
    assert(t.total_articulacoes == 1);
    assert(t.top_roteadores_idx[0] == 0);

    ResultadoAtaque atq = simular_ataque_roteador(g, 0, false);
    assert(atq.alvo_encontrado == true);
    assert(atq.sucesso == true);
    assert(atq.eh_articulacao == true);
    assert(atq.componentes_depois == 4);
    assert(atq.vertices_desconectados_da_comp == 3);

    ResultadoVC vce = alocar_firewalls_exato(g, NULL, false);
    assert(vce.sucesso && vce.total_firewalls == 1);

    liberar_resultado_vc(&vce);
    liberar_grafo(g);
}

static void testar_desconexo_ataque_e_id_invalido(TipoEstrutura tipo) {
    /* Componente maior: 0-1-2-3; componente menor: 4-5-6. */
    Grafo* g = criar_grafo_vazio(tipo, 7, false);
    assert(g != NULL);
    assert(inserir_aresta(g, 0, 1, 4));
    assert(inserir_aresta(g, 1, 2, 6));
    assert(inserir_aresta(g, 2, 3, 2));
    assert(inserir_aresta(g, 4, 5, 8));
    assert(inserir_aresta(g, 5, 6, 3));

    ResultadoTarjan t = identificar_articulacoes_tarjan(g, NULL, false);
    assert(t.componentes_conexas == 2);
    assert(t.total_articulacoes == 3);

    ResultadoKruskal k = projetar_backbone_kruskal(g, NULL, false);
    assert(k.eh_agm == false);
    assert(k.arestas_mst == 5);
    assert(k.custo_total == 23);

    ResultadoAtaque atq_menor = simular_ataque_roteador(g, 5, false);
    assert(atq_menor.alvo_encontrado == true);
    assert(atq_menor.sucesso == true);
    assert(atq_menor.eh_articulacao == true);
    assert(atq_menor.tamanho_comp_original == 3);
    assert(atq_menor.componentes_antes == 2);
    assert(atq_menor.componentes_depois == 3);
    assert(atq_menor.vertices_desconectados_da_comp == 1);

    ResultadoAtaque atq_inv = simular_ataque_roteador(g, 99999, false);
    assert(atq_inv.alvo_encontrado == false);
    assert(atq_inv.sucesso == false);

    liberar_grafo(g);
}

static void testar_grafo_sem_arestas(TipoEstrutura tipo) {
    Grafo* g = criar_grafo_vazio(tipo, 5, false);
    assert(g != NULL);

    ResultadoTarjan t = identificar_articulacoes_tarjan(g, NULL, false);
    assert(t.componentes_conexas == 5);
    assert(t.total_articulacoes == 0);

    ResultadoVC vcg = alocar_firewalls_guloso(g, NULL, false);
    ResultadoVC vce = alocar_firewalls_exato(g, NULL, false);
    assert(vcg.sucesso && vcg.total_firewalls == 0);
    assert(vce.sucesso && vce.total_firewalls == 0);

    liberar_resultado_vc(&vcg);
    liberar_resultado_vc(&vce);
    liberar_grafo(g);
}

/* Referencia independente via BFS para contar componentes ignorando um vertice. */
static int contar_componentes_referencia(int V, int adj[4][4], int ignorar) {
    bool vis[4] = {false, false, false, false};
    int comps = 0;

    for (int i = 0; i < V; i++) {
        if (i == ignorar || vis[i]) continue;
        comps++;

        int fila[4];
        int f = 0;
        int t = 0;
        vis[i] = true;
        fila[t++] = i;

        while (f < t) {
            int u = fila[f++];
            for (int v = 0; v < V; v++) {
                if (v != ignorar && adj[u][v] && !vis[v]) {
                    vis[v] = true;
                    fila[t++] = v;
                }
            }
        }
    }

    return comps;
}

static void testar_exaustivo_64_grafos(TipoEstrutura tipo) {
    const int pares[6][2] = {
        {0, 1}, {0, 2}, {0, 3}, {1, 2}, {1, 3}, {2, 3}
    };

    for (int mask_edges = 0; mask_edges < 64; mask_edges++) {
        Grafo* g = criar_grafo_vazio(tipo, 4, false);
        assert(g != NULL);

        int adj[4][4] = {{0}};
        for (int e = 0; e < 6; e++) {
            if (mask_edges & (1 << e)) {
                int u = pares[e][0];
                int v = pares[e][1];
                assert(inserir_aresta(g, u, v, 1));
                adj[u][v] = adj[v][u] = 1;
            }
        }

        int comps_ref = contar_componentes_referencia(4, adj, -1);
        int art_ref = 0;
        for (int v = 0; v < 4; v++) {
            int comps_sem_v = contar_componentes_referencia(4, adj, v);
            if (comps_sem_v > comps_ref) art_ref++;
        }

        ResultadoTarjan t = identificar_articulacoes_tarjan(g, NULL, false);
        assert(t.componentes_conexas == comps_ref);
        assert(t.total_articulacoes == art_ref);

        int otimo_forca_bruta = 4;
        for (int sub = 0; sub < 16; sub++) {
            bool valido = true;
            int bits = 0;

            for (int v = 0; v < 4; v++) {
                if (sub & (1 << v)) bits++;
            }

            for (int e = 0; e < 6; e++) {
                if (mask_edges & (1 << e)) {
                    int u = pares[e][0];
                    int v = pares[e][1];
                    if (!(sub & (1 << u)) && !(sub & (1 << v))) {
                        valido = false;
                        break;
                    }
                }
            }

            if (valido && bits < otimo_forca_bruta) {
                otimo_forca_bruta = bits;
            }
        }

        ResultadoVC vce = alocar_firewalls_exato(g, NULL, false);
        ResultadoVC vcg = alocar_firewalls_guloso(g, NULL, false);
        assert(vce.sucesso && vcg.sucesso);
        assert(vce.total_firewalls == otimo_forca_bruta);
        assert(vcg.total_firewalls >= vce.total_firewalls);

        liberar_resultado_vc(&vce);
        liberar_resultado_vc(&vcg);
        liberar_grafo(g);
    }
}

static void testar_carregador_ambas_estruturas(TipoEstrutura tipo) {
    const char* tmp_path = "tests/tmp_dataset_teste.txt";
    FILE* f = fopen(tmp_path, "w");
    assert(f != NULL);
    fprintf(f, "# Nodes: 5 Edges: 2\n");
    fprintf(f, "10 20 50\n");
    fprintf(f, "20 10 15\n");
    fprintf(f, "20 30 25\n");
    fprintf(f, "30 30 5\n");
    assert(fclose(f) == 0);

    Grafo* g = carregar_grafo_dataset(tmp_path, tipo, 0, false);
    remove(tmp_path);

    assert(g != NULL);
    assert(g->num_vertices == 5);
    assert(g->num_arestas == 2);

    ResultadoKruskal k = projetar_backbone_kruskal(g, NULL, false);
    assert(k.eh_agm == false);
    assert(k.arestas_mst == 2);
    assert(k.custo_total == 40);

    liberar_grafo(g);
}

int main(void) {
    TipoEstrutura estruturas[2] = {ESTRUTURA_LISTA, ESTRUTURA_MATRIZ};

    for (int i = 0; i < 2; i++) {
        TipoEstrutura est = estruturas[i];
        const char* nome = (est == ESTRUTURA_LISTA) ? "lista" : "matriz";

        testar_vertice_unico(est);
        printf("[OK] Caso de borda: vertice unico (%s)\n", nome);

        testar_triangulo_pesos_iguais(est);
        printf("[OK] Kruskal: triangulo com pesos iguais (%s)\n", nome);

        testar_caminho_linear(est);
        printf("[OK] Tarjan/Kruskal/VC: caminho linear (%s)\n", nome);

        testar_ciclo_fechado(est);
        printf("[OK] Tarjan/Kruskal: ciclo fechado (%s)\n", nome);

        testar_estrela(est);
        printf("[OK] Tarjan/VC: topologia estrela (%s)\n", nome);

        testar_desconexo_ataque_e_id_invalido(est);
        printf("[OK] Grafo desconexo, ataque em comp menor e ID invalido (%s)\n", nome);

        testar_grafo_sem_arestas(est);
        printf("[OK] Grafo sem arestas = 0 firewalls (%s)\n", nome);

        testar_exaustivo_64_grafos(est);
        printf("[OK] Validacao exaustiva (Tarjan + VC) em 64 grafos (%s)\n", nome);

        testar_carregador_ambas_estruturas(est);
        printf("[OK] Carregador: isolados e menor peso (%s)\n", nome);
    }

    printf("\n[SUCESSO] Todos os 18 blocos de teste passaram!\n");
    return EXIT_SUCCESS;
}
