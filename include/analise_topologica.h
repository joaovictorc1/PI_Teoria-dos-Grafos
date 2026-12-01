#ifndef ANALISE_TOPOLOGICA_H
#define ANALISE_TOPOLOGICA_H

#include "grafo.h"
#include "metricas.h"

typedef struct {
    int total_articulacoes;
    int componentes_conexas;
    int top_roteadores_idx[5];
    int top_roteadores_grau[5];
} ResultadoTarjan;

ResultadoTarjan identificar_articulacoes_tarjan(const Grafo* g, MetricasExecucao* m, bool verboso);
void simular_ataque_roteador(const Grafo* g, int id_snap_atacado);

#endif