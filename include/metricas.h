#ifndef METRICAS_H
#define METRICAS_H

#include <stddef.h>

typedef struct {
    double tempo_carga_ms;
    double tempo_tarjan_ms;
    double tempo_kruskal_ms;
    double tempo_vc_guloso_ms;
    double tempo_vc_exato_ms;
    size_t mem_estrutura_bytes;
    size_t mem_tarjan_aux_bytes;
    size_t mem_kruskal_aux_bytes;
    size_t mem_vc_aux_bytes;
    size_t mem_vc_exato_aux_bytes;
    size_t mem_pico_algoritmos_bytes;
} MetricasExecucao;

double tempo_atual_ms(void);
void iniciar_metricas(MetricasExecucao* m);
void atualizar_pico_memoria(MetricasExecucao* m, size_t bytes_aux_atual);
void formatar_bytes(size_t bytes, char* buffer, size_t tam_buf);
void imprimir_cabecalho_hardware(void);
void imprimir_resumo_sbc(const MetricasExecucao* m, const char* nome_estrutura,
                         int vertices, int arestas, int articulacoes,
                         int componentes, int arestas_mst, long custo_mst,
                         int firewalls_guloso, int firewalls_exato);

#endif