#ifndef OTIMIZACAO_H
#define OTIMIZACAO_H

#include "grafo.h"
#include "metricas.h"

typedef struct {
    int arestas_mst;
    long custo_total;
} ResultadoKruskal;

ResultadoKruskal projetar_backbone_kruskal(const Grafo* g, MetricasExecucao* m, bool verboso);
int alocar_firewalls_guloso(const Grafo* g, MetricasExecucao* m, bool verboso);
int alocar_firewalls_exato(const Grafo* g, MetricasExecucao* m, bool verboso);

#endif