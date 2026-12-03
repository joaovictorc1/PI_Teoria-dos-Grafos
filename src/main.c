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

#define DATASET_PADRAO "data/CA-GrQc_com_pesos.txt"
#define MAX_TAMANHOS_BENCHMARK 12

typedef struct {
    const char* dataset;
    int max_vertices;
    bool n_definido;
    TipoEstrutura estrutura;
    bool estrutura_definida;
    bool modo_benchmark;
    bool permitir_matriz_grande;
    bool exibir_hardware;
    int ataque_id_snap;
    bool ataque_definido;
    const char* arquivo_csv;
} ConfigCLI;

static bool parse_int_seguro(const char* str, int min_val, int* out) {
    if (!str || !*str || !out) return false;

    errno = 0;
    char* fim = NULL;
    long valor = strtol(str, &fim, 10);

    if (errno == ERANGE || fim == str || !fim || *fim != '\0') return false;
    if (valor < min_val || valor > INT_MAX) return false;

    *out = (int)valor;
    return true;
}

static bool obter_valor_argumento(int argc, char* argv[], int* indice,
                                  const char** valor, const char* opcao) {
    if (!indice || !valor || *indice + 1 >= argc ||
        argv[*indice + 1] == NULL || argv[*indice + 1][0] == '\0') {
        fprintf(stderr, "[ERRO] Valor ausente para %s.\n", opcao);
        return false;
    }

    *valor = argv[++(*indice)];
    return true;
}

static void imprimir_uso(const char* prog) {
    printf("Uso: %s [opcoes]\n", prog);
    printf("  --dataset <caminho>    Dataset de entrada (padrao: %s)\n", DATASET_PADRAO);
    printf("  -n <N>                 Numero maximo de vertices; 0 = dataset completo\n");
    printf("  --estrutura <tipo>     lista | matriz (padrao: lista)\n");
    printf("  --ataque <id>          Simula indisponibilidade de um ID original do dataset\n");
    printf("  Sem --ataque           Tenta simular automaticamente a articulacao de maior grau\n");
    printf("  --benchmark            Executa testes crescentes nas duas estruturas\n");
    printf("  --csv <arquivo>        Exporta metricas para CSV\n");
    printf("  --matriz-grande        Remove o limite preventivo de 512 MiB da matriz\n");
    printf("  --hardware             Exibe informacoes de CPU, RAM e sistema operacional\n");
    printf("  -h, --help             Exibe esta ajuda\n");
    printf("\nObservacao: --benchmark nao pode ser combinado com -n, --estrutura ou --ataque.\n");
}

static int ler_vertices_declarados(const char* caminho) {
    if (!caminho) return -1;

    FILE* arquivo = fopen(caminho, "r");
    if (!arquivo) return -1;

    char linha[512];
    int vertices = -1;

    while (fgets(linha, sizeof(linha), arquivo)) {
        int valor = 0;
        if ((sscanf(linha, "# Nodes: %d", &valor) == 1 ||
             sscanf(linha, "# nodes: %d", &valor) == 1) && valor > 0) {
            vertices = valor;
            break;
        }
    }

    if (fclose(arquivo) != 0) {
        fprintf(stderr, "[AVISO] Nao foi possivel fechar o dataset apos ler o cabecalho.\n");
    }

    return vertices;
}

static int montar_tamanhos_benchmark(const char* dataset,
                                     int tamanhos[MAX_TAMANHOS_BENCHMARK]) {
    static const int tamanhos_base[] = {
        10, 15, 20, 25, 100, 500, 1000, 2000, 4000
    };

    const int qtd_base = (int)(sizeof(tamanhos_base) / sizeof(tamanhos_base[0]));
    int vertices_declarados = ler_vertices_declarados(dataset);
    int count = 0;

    for (int i = 0;
         i < qtd_base && count < MAX_TAMANHOS_BENCHMARK - 1;
         i++) {
        if (vertices_declarados > 0 && tamanhos_base[i] >= vertices_declarados) {
            break;
        }
        tamanhos[count++] = tamanhos_base[i];
    }

    /* 0 representa a instancia completa do dataset. */
    tamanhos[count++] = 0;
    return count;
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

    ResultadoTarjan r_tarjan = identificar_articulacoes_tarjan(g, &m, verboso);

    if (r_tarjan.componentes_conexas < 1 ||
        r_tarjan.componentes_conexas > g->num_vertices) {
        fprintf(stderr,
                "[ERRO] Falha interna/alocacao no algoritmo de Tarjan (N=%d).\n",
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
            if (!r_atq.alvo_encontrado || !r_atq.sucesso ||
                r_atq.componentes_antes < 1 || r_atq.componentes_depois < 0) {
                fprintf(stderr,
                        "[ERRO] Simulacao de indisponibilidade incompleta ou inconsistente para ID %d.\n",
                        alvo);
                liberar_grafo(g);
                return false;
            }
        }
    }

    ResultadoKruskal r_kruskal = projetar_backbone_kruskal(g, &m, verboso);

    int arestas_esperadas_fgm = g->num_vertices - r_tarjan.componentes_conexas;
    if (r_kruskal.arestas_mst != arestas_esperadas_fgm) {
        fprintf(stderr,
                "[ERRO] Inconsistencia no Kruskal: %d arestas obtidas, esperado %d (|V|-C).\n",
                r_kruskal.arestas_mst, arestas_esperadas_fgm);
        liberar_grafo(g);
        return false;
    }

    ResultadoVC vc_guloso = alocar_firewalls_guloso(g, &m, verboso);
    ResultadoVC vc_exato = alocar_firewalls_exato(g, &m, verboso);

    if (!vc_guloso.sucesso || (vc_exato.executado && !vc_exato.sucesso)) {
        fprintf(stderr,
                "[ERRO] Falha durante execucao da Cobertura de Vertices (N=%d).\n",
                g->num_vertices);
        liberar_resultado_vc(&vc_guloso);
        liberar_resultado_vc(&vc_exato);
        liberar_grafo(g);
        return false;
    }

    if (vc_exato.executado && vc_guloso.total_firewalls < vc_exato.total_firewalls) {
        fprintf(stderr,
                "[ERRO] Inconsistencia matematica: guloso (%d) < exato (%d).\n",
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
        char csv_exato_ms[32];
        char csv_fw_exato[16];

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

        if (escritos < 0 || fflush(csv) != 0) {
            fprintf(stderr, "[ERRO] Falha de escrita ao gravar no arquivo CSV.\n");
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
        false,
        false,
        -1,
        false,
        NULL
    };

    for (int i = 1; i < argc; i++) {
        const char* val = NULL;

        if (strcmp(argv[i], "--dataset") == 0) {
            if (!obter_valor_argumento(argc, argv, &i, &val, "--dataset")) {
                return EXIT_FAILURE;
            }
            cfg.dataset = val;

        } else if (strcmp(argv[i], "-n") == 0) {
            if (!obter_valor_argumento(argc, argv, &i, &val, "-n") ||
                !parse_int_seguro(val, 0, &cfg.max_vertices)) {
                fprintf(stderr, "[ERRO] Valor invalido para -n.\n");
                return EXIT_FAILURE;
            }
            cfg.n_definido = true;

        } else if (strcmp(argv[i], "--estrutura") == 0) {
            if (!obter_valor_argumento(argc, argv, &i, &val, "--estrutura")) {
                return EXIT_FAILURE;
            }

            if (strcmp(val, "matriz") == 0) {
                cfg.estrutura = ESTRUTURA_MATRIZ;
            } else if (strcmp(val, "lista") == 0) {
                cfg.estrutura = ESTRUTURA_LISTA;
            } else {
                fprintf(stderr,
                        "[ERRO] Estrutura invalida: '%s' (use lista ou matriz).\n",
                        val);
                return EXIT_FAILURE;
            }
            cfg.estrutura_definida = true;

        } else if (strcmp(argv[i], "--ataque") == 0) {
            if (!obter_valor_argumento(argc, argv, &i, &val, "--ataque") ||
                !parse_int_seguro(val, 0, &cfg.ataque_id_snap)) {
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
            if (!obter_valor_argumento(argc, argv, &i, &val, "--csv")) {
                return EXIT_FAILURE;
            }
            cfg.arquivo_csv = val;

        } else if (strcmp(argv[i], "--help") == 0 ||
                   strcmp(argv[i], "-h") == 0) {
            imprimir_uso(argv[0]);
            return EXIT_SUCCESS;

        } else {
            fprintf(stderr, "[ERRO] Argumento desconhecido: '%s'\n", argv[i]);
            imprimir_uso(argv[0]);
            return EXIT_FAILURE;
        }
    }

    if (cfg.modo_benchmark &&
        (cfg.n_definido || cfg.estrutura_definida || cfg.ataque_definido)) {
        fprintf(stderr,
                "[ERRO] --benchmark nao pode ser combinado com -n, --estrutura ou --ataque.\n");
        return EXIT_FAILURE;
    }

    if (cfg.exibir_hardware) {
        imprimir_cabecalho_hardware();
    }

    FILE* csv = NULL;
    if (cfg.arquivo_csv) {
        csv = fopen(cfg.arquivo_csv, "w");
        if (!csv) {
            fprintf(stderr, "[ERRO] Nao foi possivel criar CSV: %s\n", cfg.arquivo_csv);
            return EXIT_FAILURE;
        }

        if (fprintf(
                csv,
                "estrutura,V,E,V_mais_E,carga_ms,tarjan_ms,kruskal_ms,vc_guloso_ms,vc_exato_ms,mem_estrutura_bytes,mem_pico_bytes,articulacoes,componentes,mst_arestas,mst_custo,fw_guloso,fw_exato\n"
            ) < 0) {
            fprintf(stderr, "[ERRO] Falha ao escrever cabecalho do CSV.\n");
            fclose(csv);
            return EXIT_FAILURE;
        }
    }

    bool tudo_ok = true;

    if (cfg.modo_benchmark) {
        int tamanhos[MAX_TAMANHOS_BENCHMARK];
        int qtd = montar_tamanhos_benchmark(cfg.dataset, tamanhos);

        printf("\n=== PROTOCOLO EXPERIMENTAL (BENCHMARK ADAPTATIVO) ===\n");

        for (int i = 0; i < qtd; i++) {
            int n_alvo = tamanhos[i];
            int v_real = -1;

            if (!executar_experimento(cfg.dataset, n_alvo, ESTRUTURA_LISTA,
                                      cfg.permitir_matriz_grande, -1, false, csv,
                                      &v_real)) {
                tudo_ok = false;
                break;
            }

            if (!executar_experimento(cfg.dataset, n_alvo, ESTRUTURA_MATRIZ,
                                      cfg.permitir_matriz_grande, -1, false, csv,
                                      NULL)) {
                tudo_ok = false;
                break;
            }

            if (n_alvo > 0 && v_real < n_alvo) {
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
            fprintf(stderr,
                    "[ERRO] Falha ao fechar/salvar arquivo CSV: %s\n",
                    cfg.arquivo_csv);
            return EXIT_FAILURE;
        }

        if (tudo_ok) {
            printf("\n[OK] Resultados exportados com sucesso para %s\n",
                   cfg.arquivo_csv);
        } else {
            fprintf(stderr,
                    "\n[AVISO] Execucao interrompida; o CSV pode estar incompleto.\n");
        }
    }

    return tudo_ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
