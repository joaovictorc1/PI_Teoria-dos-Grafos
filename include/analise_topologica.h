#ifndef ANALISE_TOPOLOGICA_H
#define ANALISE_TOPOLOGICA_H

#include <stdbool.h>
#include "grafo.h"
#include "metricas.h"

typedef struct {
    int total_articulacoes;
    int componentes_conexas;
    int top_roteadores_idx[5];
    int top_roteadores_grau[5];
} ResultadoTarjan;

typedef struct {
    bool alvo_encontrado;
    bool sucesso;
    bool eh_articulacao;
    int componentes_antes;
    int componentes_depois;
    int tamanho_comp_original;
    int maior_subcomp_restante;
    int vertices_desconectados_da_comp;
} ResultadoAtaque;

ResultadoTarjan identificar_articulacoes_tarjan(
    const Grafo* g,
    MetricasExecucao* m,
    bool verboso
);

ResultadoAtaque simular_ataque_roteador(
    const Grafo* g,
    int id_snap_atacado,
    bool verboso
);

#endif