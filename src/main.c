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

/* Quando migrar para o Rocketfuel, altere apenas esta macro: */
#define DATASET_PADRAO "data/CA-GrQc_com_pesos.txt"

typedef struct {
    const char* dataset;
    int max_vertices;
    bool n_definido;
    TipoEstrutura estrutura;
    bool modo_benchmark;
    bool permitir_matriz_grande;
    int ataque_id_snap;
    bool ataque_definido;
    bool exibir_hardware;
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
    printf("  --dataset <caminho>    Caminho do dataset (padrao: %s)\n", DATASET_PADRAO);
    printf("  -n <N>                 Numero de vertices via subgrafo BFS (0 = grafo completo)\n");
    printf("  --estrutura <tipo>     lista | matriz (padrao: lista)\n");
    printf("  --ataque <id_snap>     Simula indisponibilidade de um roteador especifico\n");
    printf("  --benchmark            Executa bateria experimental escalonada (incompativel com -n/--ataque)\n");
    printf("  --csv <arquivo>        Exporta metricas experimentais para CSV\n");
    printf("  --matriz-grande        Permite matriz acima de 512 MB (use com cautela)\n");
    printf("  --hardware             Exibe especificacoes de CPU/RAM/SO no inicio\n");
    printf("  -h, --help             Exibe esta mensagem de ajuda\n");
}

static bool executar_experimento(const char* dataset, int n_alvo, TipoEstrutura tipo,
                                 bool permitir_matriz_grande, int ataque_id,
                                 bool verboso, FILE* csv, int* vertices_reais_out) {
    if (vertices_reais_out) *vertices_reais_out = -1;

    MetricasExecucao m;
    iniciar_metricas(&m);

    double t0 = tempo_atual_ms();
    Grafo* g = carregar_grafo_dataset(dataset, tipo, n_alvo, permitir_matriz_grande);
    double t1 = tempo_atual_ms();

    if (!g || g->num_vertices <= 0) {
        fprintf(stderr, "[ERRO] Falha ao carregar instancia para N=%d (%s).\n",
                n_alvo, (tipo == ESTRUTURA_LISTA) ? "Lista" : "Matriz");
        liberar_grafo(g);
        return false;
    }

    if (vertices_reais_out) *vertices_reais_out = g->num_vertices;

    m.tempo_carga_ms = t1 - t0;
    m.mem_estrutura_bytes = g->bytes_alocados;
    m.mem_pico_algoritmos_bytes = g->bytes_alocados;

    /* ==================== FASE I: TOPOLOGIA E CONECTIVIDADE ==================== */
    ResultadoTarjan r_tarjan = identificar_articulacoes_tarjan(g, &m, verboso);

    /* Todo grafo nao vazio possui pelo menos 1 componente conexa; 0 indica falha interna/OOM */
    if (r_tarjan.componentes_conexas <= 0) {
        fprintf(stderr, "[ERRO] Falha de execucao/alocacao no algoritmo de Tarjan (N=%d).\n",
                g->num_vertices);
        liberar_grafo(g);
        return false;
    }

    if (verboso) {
        int alvo = -1;
        if (ataque_id >= 0) {
            alvo = ataque_id;
        } else if (r_tarjan.top_roteadores_idx[0] != -1) {
            alvo = g->id_original[r_tarjan.top_roteadores_idx[0]];
        }

        if (alvo >= 0) {
            ResultadoAtaque r_atq = simular_ataque_roteador(g, alvo, true);
            if (!r_atq.alvo_encontrado) {
                fprintf(stderr, "[ERRO] Falha na simulacao de indisponibilidade para ID %d.\n", alvo);
                liberar_grafo(g);
                return false;
            }
        }
    }

    /* ==================== FASE II: OTIMIZACAO E COMPLEXIDADE =================== */
    ResultadoKruskal r_kruskal = projetar_backbone_kruskal(g, &m, verboso);

    /* Validacao matematica: em qualquer grafo, |E_FGM| == |V| - C */
    int arestas_esperadas_fgm = g->num_vertices - r_tarjan.componentes_conexas;
    if (r_kruskal.arestas_mst != arestas_esperadas_fgm) {
        fprintf(stderr, "[ERRO] Inconsistencia no Kruskal: obtido %d arestas, esperado %d (|V|-C = %d-%d).\n",
                r_kruskal.arestas_mst, arestas_esperadas_fgm,
                g->num_vertices, r_tarjan.componentes_conexas);
        liberar_grafo(g);
        return false;
    }

    ResultadoVC vc_guloso = alocar_firewalls_guloso(g, &m, verboso);
    ResultadoVC vc_exato = alocar_firewalls_exato(g, &m, verboso);

    if (!vc_guloso.sucesso || (vc_exato.executado && !vc_exato.sucesso)) {
        fprintf(stderr, "[ERRO] Falha durante execucao da Cobertura de Vertices (N=%d).\n",
                g->num_vertices);
        liberar_resultado_vc(&vc_guloso);
        liberar_resultado_vc(&vc_exato);
        liberar_grafo(g);
        return false;
    }

    /* Validacao matematica: a heuristica nunca pode usar menos vertices que o otimo exato */
    if (vc_exato.executado && vc_guloso.total_firewalls < vc_exato.total_firewalls) {
        fprintf(stderr, "[ERRO] Inconsistencia no Vertex Cover: guloso (%d) < exato (%d).\n",
                vc_guloso.total_firewalls, vc_exato.total_firewalls);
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

        int escritos = fprintf(
            csv,
            "%s,%d,%d,%d,%.4f,%.4f,%.4f,%.4f,%s,%llu,%llu,%d,%d,%d,%ld,%d,%s\n",
            (tipo == ESTRUTURA_LISTA) ? "Lista" : "Matriz",
            g->num_vertices, g->num_arestas, g->num_vertices + g->num_arestas,
            m.tempo_carga_ms, m.tempo_tarjan_ms, m.tempo_kruskal_ms,
            m.tempo_vc_guloso_ms, csv_exato_ms,
            (unsigned long long)m.mem_estrutura_bytes,
            (unsigned long long)m.mem_pico_algoritmos_bytes,
            r_tarjan.total_articulacoes, r_tarjan.componentes_conexas,
            r_kruskal.arestas_mst, r_kruskal.custo_total,
            vc_guloso.total_firewalls, csv_fw_exato
        );

        if (escritos < 0) {
            fprintf(stderr, "[ERRO] Falha de escrita ao gravar linha no arquivo CSV.\n");
            liberar_resultado_vc(&vc_guloso);
            liberar_resultado_vc(&vc_exato);
            liberar_grafo(g);
            return false;
        }
    }

    liberar_resultado_vc(&vc_guloso);
    liberar_resultado_vc(&vc_exato);
    liberar_grafo(g);
    return true;
}

int main(int argc, char* argv[]) {
    ConfigCLI cfg = {
        DATASET_PADRAO,
        0,
        false,
        ESTRUTURA_LISTA,
        false,
        false,
        -1,
        false,
        false,
        NULL
    };

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--dataset") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "[ERRO] --dataset exige o caminho do arquivo.\n");
                return EXIT_FAILURE;
            }
            cfg.dataset = argv[++i];
        } else if (strcmp(argv[i], "-n") == 0) {
            if (i + 1 >= argc || !parse_int_seguro(argv[++i], 0, &cfg.max_vertices)) {
                fprintf(stderr, "[ERRO] Valor invalido para -n.\n");
                return EXIT_FAILURE;
            }
            cfg.n_definido = true;
        } else if (strcmp(argv[i], "--estrutura") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "[ERRO] --estrutura exige 'lista' ou 'matriz'.\n");
                return EXIT_FAILURE;
            }
            const char* t = argv[++i];
            if (strcmp(t, "matriz") == 0) cfg.estrutura = ESTRUTURA_MATRIZ;
            else if (strcmp(t, "lista") == 0) cfg.estrutura = ESTRUTURA_LISTA;
            else {
                fprintf(stderr, "[ERRO] Estrutura invalida: '%s' (use lista ou matriz).\n", t);
                return EXIT_FAILURE;
            }
        } else if (strcmp(argv[i], "--ataque") == 0) {
            if (i + 1 >= argc || !parse_int_seguro(argv[++i], 0, &cfg.ataque_id_snap)) {
                fprintf(stderr, "[ERRO] ID invalido para --ataque.\n");
                return EXIT_FAILURE;
            }
            cfg.ataque_definido = true;
        } else if (strcmp(argv[i], "--benchmark") == 0) {
            cfg.modo_benchmark = true;
        } else if (strcmp(argv[i], "--matriz-grande") == 0) {
            cfg.permitir_matriz_grande = true;
        } else if (strcmp(argv[i], "--hardware") == 0) {
            cfg.exibir_hardware = true;
        } else if (strcmp(argv[i], "--csv") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "[ERRO] --csv exige o caminho do arquivo de saida.\n");
                return EXIT_FAILURE;
            }
            cfg.arquivo_csv = argv[++i];
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            imprimir_uso(argv[0]);
            return EXIT_SUCCESS;
        } else {
            fprintf(stderr, "[ERRO] Argumento desconhecido: '%s'\n", argv[i]);
            imprimir_uso(argv[0]);
            return EXIT_FAILURE;
        }
    }

    if (cfg.modo_benchmark && (cfg.n_definido || cfg.ataque_definido)) {
        fprintf(stderr, "[ERRO] --benchmark nao pode ser combinado com -n ou --ataque.\n");
        return EXIT_FAILURE;
    }

    if (cfg.exibir_hardware) {
        //imprimir_cabecalho_hardware();
    }

    FILE* csv = NULL;
    if (cfg.arquivo_csv) {
        csv = fopen(cfg.arquivo_csv, "w");
        if (!csv) {
            fprintf(stderr, "[ERRO] Nao foi possivel criar CSV: %s\n", cfg.arquivo_csv);
            return EXIT_FAILURE;
        }
        if (fprintf(csv, "estrutura,V,E,V_mais_E,carga_ms,tarjan_ms,kruskal_ms,vc_guloso_ms,vc_exato_ms,mem_estrutura_bytes,mem_pico_bytes,articulacoes,componentes,mst_arestas,mst_custo,fw_guloso,fw_exato\n") < 0) {
            fprintf(stderr, "[ERRO] Falha ao escrever cabecalho do CSV.\n");
            fclose(csv);
            return EXIT_FAILURE;
        }
    }

    bool tudo_ok = true;

    if (cfg.modo_benchmark) {
        const int tamanhos[] = {10, 15, 20, 25, 100, 500, 1000, 2000, 4000, 0};
        int qtd = (int)(sizeof(tamanhos) / sizeof(tamanhos[0]));
        int ultimo_v_executado = -1;

        printf("\n=== PROTOCOLO EXPERIMENTAL (TESTE DE ESTRESSE ESCALONADO) ===\n");
        for (int i = 0; i < qtd; i++) {
            int n_alvo = tamanhos[i];
            /* Evita executar instancias repetidas quando o dataset possui menos vertices que n_alvo */
            if (ultimo_v_executado > 0 && n_alvo > ultimo_v_executado) {
                continue;
            }

            int v_real_lista = -1;
            if (!executar_experimento(cfg.dataset, n_alvo, ESTRUTURA_LISTA,
                                      cfg.permitir_matriz_grande, -1, false, csv,
                                      &v_real_lista)) {
                tudo_ok = false;
                break;
            }

            if (!executar_experimento(cfg.dataset, n_alvo, ESTRUTURA_MATRIZ,
                                      cfg.permitir_matriz_grande, -1, false, csv,
                                      NULL)) {
                tudo_ok = false;
                break;
            }

            ultimo_v_executado = v_real_lista;
            if (n_alvo > 0 && v_real_lista < n_alvo) {
                /* Ja atingiu o tamanho total do dataset; encerra o loop sem duplicar o grafo completo */
                break;
            }
        }
    } else {
        tudo_ok = executar_experimento(cfg.dataset, cfg.max_vertices, cfg.estrutura,
                                       cfg.permitir_matriz_grande, cfg.ataque_id_snap,
                                       true, csv, NULL);
    }

    if (csv) {
        if (fclose(csv) != 0) {
            fprintf(stderr, "[ERRO] Falha ao fechar/salvar arquivo CSV: %s\n", cfg.arquivo_csv);
            return EXIT_FAILURE;
        }
        if (tudo_ok) {
            printf("\n[OK] Resultados exportados com sucesso para %s\n", cfg.arquivo_csv);
        } else {
            fprintf(stderr, "\n[AVISO] Benchmark interrompido por erro; CSV pode estar parcial.\n");
        }
    }

    return tudo_ok ? EXIT_SUCCESS : EXIT_FAILURE;
}