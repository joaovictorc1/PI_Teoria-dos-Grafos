#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <assert.h>
#include "grafo.h"
#include "analise_topologica.h"
#include "otimizacao.h"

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
    assert(atq.eh_articulacao == true);
    assert(atq.componentes_antes == 1);
    assert(atq.componentes_depois == 2);
    assert(atq.vertices_desconectados_da_comp == 1);

    ResultadoKruskal k = projetar_backbone_kruskal(g, NULL, false);
    assert(k.eh_arvore_unica == true);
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
    assert(atq.eh_articulacao == false);
    assert(atq.componentes_depois == 1);
    assert(atq.vertices_desconectados_da_comp == 0);

    ResultadoKruskal k = projetar_backbone_kruskal(g, NULL, false);
    assert(k.eh_arvore_unica == true);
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
    assert(atq.eh_articulacao == true);
    assert(atq.componentes_depois == 4);
    assert(atq.vertices_desconectados_da_comp == 3);

    ResultadoVC vce = alocar_firewalls_exato(g, NULL, false);
    assert(vce.sucesso && vce.total_firewalls == 1);

    liberar_resultado_vc(&vce);
    liberar_grafo(g);
}

static void testar_grafo_desconexo_e_isolado(TipoEstrutura tipo) {
    Grafo* g = criar_grafo_vazio(tipo, 6, false);
    assert(g != NULL);
    assert(inserir_aresta(g, 0, 1, 4));
    assert(inserir_aresta(g, 1, 2, 6));
    assert(inserir_aresta(g, 3, 4, 8));

    ResultadoTarjan t = identificar_articulacoes_tarjan(g, NULL, false);
    assert(t.componentes_conexas == 3);
    assert(t.total_articulacoes == 1);

    ResultadoKruskal k = projetar_backbone_kruskal(g, NULL, false);
    assert(k.eh_arvore_unica == false);
    assert(k.arestas_mst == 3);
    assert(k.custo_total == 18);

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

static void testar_vc_exato_64_grafos(TipoEstrutura tipo) {
    const int pares[6][2] = {
        {0, 1}, {0, 2}, {0, 3}, {1, 2}, {1, 3}, {2, 3}
    };

    for (int mask_edges = 0; mask_edges < 64; mask_edges++) {
        Grafo* g = criar_grafo_vazio(tipo, 4, false);
        assert(g != NULL);

        for (int e = 0; e < 6; e++) {
            if (mask_edges & (1 << e)) {
                assert(inserir_aresta(g, pares[e][0], pares[e][1], 1));
            }
        }

        /* Forca bruta sobre os 16 subconjuntos de 4 vertices */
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

static void testar_carregador_isolados_e_duplicatas(void) {
    const char* tmp_path = "tests/tmp_dataset_teste.txt";
    FILE* f = fopen(tmp_path, "w");
    assert(f != NULL);
    fprintf(f, "# Nodes: 5 Edges: 2\n");
    fprintf(f, "10 20 50\n");
    fprintf(f, "20 10 15\n"); /* duplicata invertida com menor peso */
    fprintf(f, "20 30 25\n");
    fprintf(f, "30 30 5\n");  /* auto-laco deve ser ignorado */
    fclose(f);

    Grafo* g = carregar_grafo_dataset(tmp_path, ESTRUTURA_LISTA, 0, false);
    remove(tmp_path);

    assert(g != NULL);
    assert(g->num_vertices == 5); /* 3 conectados + 2 isolados do cabecalho */
    assert(g->num_arestas == 2);

    ResultadoKruskal k = projetar_backbone_kruskal(g, NULL, false);
    assert(k.arestas_mst == 2);
    assert(k.custo_total == 40); /* 15 + 25 = 40 */

    liberar_grafo(g);
}

int main(void) {
    TipoEstrutura estruturas[2] = {ESTRUTURA_LISTA, ESTRUTURA_MATRIZ};

    for (int i = 0; i < 2; i++) {
        TipoEstrutura est = estruturas[i];
        const char* nome = (est == ESTRUTURA_LISTA) ? "lista" : "matriz";

        testar_caminho_linear(est);
        printf("[OK] Tarjan/Kruskal/VC: caminho linear (%s)\n", nome);

        testar_ciclo_fechado(est);
        printf("[OK] Tarjan/Kruskal: ciclo fechado (%s)\n", nome);

        testar_estrela(est);
        printf("[OK] Tarjan/VC: topologia estrela (%s)\n", nome);

        testar_grafo_desconexo_e_isolado(est);
        printf("[OK] Componentes desconexas e FGM (%s)\n", nome);

        testar_grafo_sem_arestas(est);
        printf("[OK] Grafo sem arestas = 0 firewalls (%s)\n", nome);

        testar_vc_exato_64_grafos(est);
        printf("[OK] Cobertura exata vs forca bruta: 64 grafos (%s)\n", nome);
    }

    testar_carregador_isolados_e_duplicatas();
    printf("[OK] Carregador: vertices isolados e menor peso entre duplicatas\n");

    printf("\n[SUCESSO] Todos os testes unitarios passaram!\n");
    return 0;
}