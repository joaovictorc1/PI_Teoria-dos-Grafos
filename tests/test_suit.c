#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include "grafo.h"
#include "analise_topologica.h"
#include "otimizacao.h"

static void testar_caminho_linear(TipoEstrutura tipo) {
    /* 0 - 1 - 2 - 3: articulacoes = 2 (vertices 1 e 2), MST = 3 arestas, VC otimo = 2 */
    Grafo* g = criar_grafo_vazio(tipo, 4, false);
    assert(g != NULL);
    assert(inserir_aresta(g, 0, 1, 10));
    assert(inserir_aresta(g, 1, 2, 20));
    assert(inserir_aresta(g, 2, 3, 30));

    ResultadoTarjan t = identificar_articulacoes_tarjan(g, NULL, false);
    assert(t.componentes_conexas == 1);
    assert(t.total_articulacoes == 2);

    ResultadoAtaque atq = simular_ataque_roteador(g, 1, false);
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
    /* Ciclo 0-1-2-3-0: 0 articulacoes, MST = 3 arestas (descarta a mais cara) */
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
    assert(k.arestas_mst == 3);
    assert(k.custo_total == 30);

    liberar_grafo(g);
}

static void testar_estrela(TipoEstrutura tipo) {
    /* Centro 0 ligado a 1, 2, 3, 4: 1 articulacao (centro), VC otimo = 1 */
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
    /* Comp 1: 0-1-2 | Comp 2: 3-4 | Comp 3: 5 (isolado) */
    Grafo* g = criar_grafo_vazio(tipo, 6, false);
    assert(g != NULL);
    assert(inserir_aresta(g, 0, 1, 4));
    assert(inserir_aresta(g, 1, 2, 6));
    assert(inserir_aresta(g, 3, 4, 8));

    ResultadoTarjan t = identificar_articulacoes_tarjan(g, NULL, false);
    assert(t.componentes_conexas == 3);
    assert(t.total_articulacoes == 1); /* apenas vertice 1 */

    ResultadoKruskal k = projetar_backbone_kruskal(g, NULL, false);
    assert(k.eh_arvore_unica == false); /* Floresta Geradora Minima */
    assert(k.arestas_mst == 3);        /* V(6) - C(3) = 3 */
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

int main(void) {
    TipoEstrutura estruturas[2] = {ESTRUTURA_LISTA, ESTRUTURA_MATRIZ};

    for (int i = 0; i < 2; i++) {
        TipoEstrutura est = estruturas[i];
        testar_caminho_linear(est);
        testar_ciclo_fechado(est);
        testar_estrela(est);
        testar_grafo_desconexo_e_isolado(est);
        testar_grafo_sem_arestas(est);
    }

    printf("[OK] Todos os 10 casos de teste (Lista e Matriz) passaram com sucesso!\n");
    return 0;
}