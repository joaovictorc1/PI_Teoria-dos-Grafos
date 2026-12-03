#ifndef OTIMIZACAO_H
#define OTIMIZACAO_H

#include <stdbool.h>
#include "grafo.h"
#include "metricas.h"

typedef struct {
    int arestas_mst;
    long custo_total;
    bool eh_arvore_unica;
} ResultadoKruskal;

typedef struct {
    bool executado;
    bool sucesso;
    int total_firewalls;
    int* ids_firewalls;
} ResultadoVC;

ResultadoKruskal projetar_backbone_kruskal(const Grafo* g, MetricasExecucao* m, bool verboso);
ResultadoVC alocar_firewalls_guloso(const Grafo* g, MetricasExecucao* m, bool verboso);
ResultadoVC alocar_firewalls_exato(const Grafo* g, MetricasExecucao* m, bool verboso);
void liberar_resultado_vc(ResultadoVC* res);

#endif