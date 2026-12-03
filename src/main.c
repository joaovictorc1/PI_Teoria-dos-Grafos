#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <errno.h>
#include <limits.h>
#include "grafo.h"
#include "metricas.h"
#include "analise_topologica.h"
#include "otimizacao.h"

typedef struct {
    const char* dataset;
    int max_vertices;
    TipoEstrutura estrutura;
    bool modo_benchmark;
    bool permitir_matriz_grande;
    int ataque_id_snap;
    const char* arquivo_csv;
} ConfigCLI;

static bool parse_int_seguro(const char* str, int min_val, int* out) {
    if (!str || *str == '\0') return false;
    errno = 0;
    char* fim = NULL;
    long val = strtol(str, &fim, 10);
    if (errno != 0 || fim == str || *fim != '\0') return false;
    if (val < min_val || val > INT_MAX) return false;
    *out = (int)val;
    return true;
}

static void imprimir_uso(const char* prog) {
    printf("Uso: %s [opcoes]\n", prog);
    printf("  --dataset <caminho>    Caminho do dataset (padrao: data/CA-GrQc_com_pesos.txt)\n");
    printf("  -n <N>                 Numero de vertices via subgrafo BFS (0 = todos)\n");
    printf("  --estrutura <tipo>     lista | matriz (padrao: lista)\n");
    printf("  --ataque <id_snap>     Simula indisponibilidade de um roteador especifico\n");
    printf("  --benchmark            Executa bateria SBC (N=10,15,20,25,100..5242)\n");
    printf("  --csv <arquivo>        Exporta resultados para CSV\n");
    printf("  --matriz-grande        Permite matriz acima de 512 MB (use com cautela)\n");
}

static bool executar_experimento(const char* dataset, int n_alvo, TipoEstrutura tipo,
                                 bool permitir_matriz_grande, int ataque_id,
                                 bool verboso, FILE* csv) {
    MetricasExecucao m;
    iniciar_metricas(&m);

    double t0 = tempo_atual_ms();
    Grafo* g = carregar_grafo_dataset(dataset, tipo, n_alvo, permitir_matriz_grande);
    double t1 = tempo_atual_ms();

    if (!g) {
        fprintf(stderr, "[AVISO] Experimento abortado para N=%d (%s).\n",
                n_alvo, (tipo == ESTRUTURA_LISTA) ? "Lista" : "Matriz");
        return false;
    }

    m.tempo_carga_ms = t1 - t0;
    m.mem_estrutura_bytes = g->bytes_alocados;
    m.mem_pico_algoritmos_bytes = g->bytes_alocados;

    /* ==================== FASE I: TOPOLOGIA E CONECTIVIDADE ==================== */
    ResultadoTarjan r_tarjan = identificar_articulacoes_tarjan(g, &m, verboso);

    if (verboso) {
        if (ataque_id >= 0) {
            simular_ataque_roteador(g, ataque_id, true);
        } else if (r_tarjan.top_roteadores_idx[0] != -1) {
            simular_ataque_roteador(g, g->id_original[r_tarjan.top_roteadores_idx[0]], true);
        }
    }

    /* ==================== FASE II: OTIMIZACAO E COMPLEXIDADE =================== */
    ResultadoKruskal r_kruskal = projetar_backbone_kruskal(g, &m, verboso);
    ResultadoVC vc_guloso = alocar_firewalls_guloso(g, &m, verboso);
    ResultadoVC vc_exato = alocar_firewalls_exato(g, &m, verboso);

    if (!vc_guloso.sucesso || (vc_exato.executado && !vc_exato.sucesso)) {
        fprintf(stderr, "[ERRO] Falha durante execucao da Cobertura de Vertices.\n");
        liberar_resultado_vc(&vc_guloso);
        liberar_resultado_vc(&vc_exato);
        liberar_grafo(g);
        return false;
    }

    const char* nome_est = (tipo == ESTRUTURA_LISTA)
                               ? "Lista de Adjacencia"
                               : "Matriz de Adjacencia";

    int fw_exato_val = vc_exato.executado ? vc_exato.total_firewalls : -1;

    if (verboso) {
        imprimir_resumo_sbc(&m, nome_est, g->num_vertices, g->num_arestas,
                            r_tarjan.total_articulacoes, r_tarjan.componentes_conexas,
                            r_kruskal.arestas_mst, r_kruskal.custo_total,
                            vc_guloso.total_firewalls, fw_exato_val);
    } else {
        char exato_str[24];
        if (vc_exato.executado) {
            snprintf(exato_str, sizeof(exato_str), "%d (%.2fms)",
                     vc_exato.total_firewalls, m.tempo_vc_exato_ms);
        } else {
            snprintf(exato_str, sizeof(exato_str), "NA");
        }
        printf("%-6s | N=%5d | E=%5d | Carga=%7.2fms | Tarjan=%7.2fms | Kruskal=%7.2fms | VCG=%7.2fms | VCEx=%-12s | MemEst=%.2fMB\n",
               (tipo == ESTRUTURA_LISTA) ? "Lista" : "Matriz",
               g->num_vertices, g->num_arestas, m.tempo_carga_ms,
               m.tempo_tarjan_ms, m.tempo_kruskal_ms, m.tempo_vc_guloso_ms,
               exato_str,
               (double)m.mem_estrutura_bytes / (1024.0 * 1024.0));
    }

    if (csv) {
        char csv_exato_ms[32], csv_fw_exato[16];
        if (vc_exato.executado) {
            snprintf(csv_exato_ms, sizeof(csv_exato_ms), "%.4f", m.tempo_vc_exato_ms);
            snprintf(csv_fw_exato, sizeof(csv_fw_exato), "%d", vc_exato.total_firewalls);
        } else {
            snprintf(csv_exato_ms, sizeof(csv_exato_ms), "NA");
            snprintf(csv_fw_exato, sizeof(csv_fw_exato), "NA");
        }

        fprintf(csv, "%s,%d,%d,%d,%.4f,%.4f,%.4f,%.4f,%s,%llu,%llu,%d,%d,%d,%ld,%d,%s\n",
                (tipo == ESTRUTURA_LISTA) ? "Lista" : "Matriz",
                g->num_vertices, g->num_arestas, g->num_vertices + g->num_arestas,
                m.tempo_carga_ms, m.tempo_tarjan_ms, m.tempo_kruskal_ms,
                m.tempo_vc_guloso_ms, csv_exato_ms,
                (unsigned long long)m.mem_estrutura_bytes,
                (unsigned long long)m.mem_pico_algoritmos_bytes,
                r_tarjan.total_articulacoes, r_tarjan.componentes_conexas,
                r_kruskal.arestas_mst, r_kruskal.custo_total,
                vc_guloso.total_firewalls, csv_fw_exato);
    }

    liberar_resultado_vc(&vc_guloso);
    liberar_resultado_vc(&vc_exato);
    liberar_grafo(g);
    return true;
}

int main(int argc, char* argv[]) {
    ConfigCLI cfg = {
        "data/CA-GrQc_com_pesos.txt",
        0,
        ESTRUTURA_LISTA,
        false,
        false,
        -1,
        NULL
    };

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--dataset") == 0 && i + 1 < argc) {
            cfg.dataset = argv[++i];
        } else if (strcmp(argv[i], "-n") == 0 && i + 1 < argc) {
            if (!parse_int_seguro(argv[++i], 0, &cfg.max_vertices)) {
                fprintf(stderr, "[ERRO] Valor invalido para -n: '%s'\n", argv[i]);
                return EXIT_FAILURE;
            }
        } else if (strcmp(argv[i], "--estrutura") == 0 && i + 1 < argc) {
            const char* t = argv[++i];
            if (strcmp(t, "matriz") == 0) cfg.estrutura = ESTRUTURA_MATRIZ;
            else if (strcmp(t, "lista") == 0) cfg.estrutura = ESTRUTURA_LISTA;
            else {
                fprintf(stderr, "[ERRO] Estrutura invalida: '%s' (use lista ou matriz)\n", t);
                return EXIT_FAILURE;
            }
        } else if (strcmp(argv[i], "--ataque") == 0 && i + 1 < argc) {
            if (!parse_int_seguro(argv[++i], 0, &cfg.ataque_id_snap)) {
                fprintf(stderr, "[ERRO] ID invalido para --ataque: '%s'\n", argv[i]);
                return EXIT_FAILURE;
            }
        } else if (strcmp(argv[i], "--benchmark") == 0) {
            cfg.modo_benchmark = true;
        } else if (strcmp(argv[i], "--matriz-grande") == 0) {
            cfg.permitir_matriz_grande = true;
        } else if (strcmp(argv[i], "--csv") == 0 && i + 1 < argc) {
            cfg.arquivo_csv = argv[++i];
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            imprimir_uso(argv[0]);
            return EXIT_SUCCESS;
        } else {
            fprintf(stderr, "[ERRO] Argumento desconhecido ou incompleto: '%s'\n", argv[i]);
            imprimir_uso(argv[0]);
            return EXIT_FAILURE;
        }
    }

    //imprimir_cabecalho_hardware();

    FILE* csv = NULL;
    if (cfg.arquivo_csv) {
        csv = fopen(cfg.arquivo_csv, "w");
        if (csv) {
            fprintf(csv, "estrutura,V,E,V_mais_E,carga_ms,tarjan_ms,kruskal_ms,vc_guloso_ms,vc_exato_ms,mem_estrutura_bytes,mem_pico_bytes,articulacoes,componentes,mst_arestas,mst_custo,fw_guloso,fw_exato\n");
        } else {
            fprintf(stderr, "[ERRO] Nao foi possivel criar CSV: %s\n", cfg.arquivo_csv);
            return EXIT_FAILURE;
        }
    }

    bool tudo_ok = true;

    if (cfg.modo_benchmark) {
        const int tamanhos[] = {10, 15, 20, 25, 100, 500, 1000, 2000, 4000, 0};
        int qtd = (int)(sizeof(tamanhos) / sizeof(tamanhos[0]));

        printf("\n=== PROTOCOLO EXPERIMENTAL (TESTE DE ESTRESSE N=10..5242) ===\n");
        for (int i = 0; i < qtd; i++) {
            if (!executar_experimento(cfg.dataset, tamanhos[i], ESTRUTURA_LISTA,
                                      cfg.permitir_matriz_grande, -1, false, csv)) {
                tudo_ok = false;
            }
            if (!executar_experimento(cfg.dataset, tamanhos[i], ESTRUTURA_MATRIZ,
                                      cfg.permitir_matriz_grande, -1, false, csv)) {
                tudo_ok = false;
            }
        }
    } else {
        tudo_ok = executar_experimento(cfg.dataset, cfg.max_vertices, cfg.estrutura,
                                       cfg.permitir_matriz_grande, cfg.ataque_id_snap,
                                       true, csv);
    }

    if (csv) {
        fclose(csv);
        printf("\n[OK] Resultados exportados para %s\n", cfg.arquivo_csv);
    }

    return tudo_ok ? EXIT_SUCCESS : EXIT_FAILURE;
}