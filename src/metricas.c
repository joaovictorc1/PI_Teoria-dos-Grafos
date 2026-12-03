#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include "metricas.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <time.h>
#endif

double tempo_atual_ms(void) {
#ifdef _WIN32
    static LARGE_INTEGER freq;
    static int inicializado = 0;
    if (!inicializado) {
        QueryPerformanceFrequency(&freq);
        inicializado = 1;
    }
    LARGE_INTEGER agora;
    QueryPerformanceCounter(&agora);
    return ((double)agora.QuadPart * 1000.0) / (double)freq.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1000000.0;
#endif
}

void iniciar_metricas(MetricasExecucao* m) {
    memset(m, 0, sizeof(MetricasExecucao));
}

void atualizar_pico_memoria(MetricasExecucao* m, size_t bytes_aux_atual) {
    if (!m) return;
    size_t total = m->mem_estrutura_bytes + bytes_aux_atual;
    if (total > m->mem_pico_algoritmos_bytes) {
        m->mem_pico_algoritmos_bytes = total;
    }
}

void formatar_bytes(size_t bytes, char* buffer, size_t tam_buf) {
    if (bytes < 1024ULL) {
        snprintf(buffer, tam_buf, "%llu B", (unsigned long long)bytes);
    } else if (bytes < 1024ULL * 1024ULL) {
        snprintf(buffer, tam_buf, "%.2f KB (%llu B)",
                 (double)bytes / 1024.0, (unsigned long long)bytes);
    } else {
        snprintf(buffer, tam_buf, "%.2f MB (%llu B)",
                 (double)bytes / (1024.0 * 1024.0), (unsigned long long)bytes);
    }
}

void imprimir_cabecalho_hardware(void) {
#ifdef _WIN32
    const char* so = "Windows";
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    unsigned int nucleos = (unsigned int)si.dwNumberOfProcessors;
    MEMORYSTATUSEX mem_info;
    mem_info.dwLength = sizeof(mem_info);
    double ram_gb = 0.0;
    if (GlobalMemoryStatusEx(&mem_info)) {
        ram_gb = (double)mem_info.ullTotalPhys / (1024.0 * 1024.0 * 1024.0);
    }
#else
    const char* so = "Linux/POSIX";
    unsigned int nucleos = 0;
    double ram_gb = 0.0;
#endif

#if defined(__x86_64__) || defined(_M_X64)
    const char* arch = "x86_64";
#elif defined(__aarch64__) || defined(_M_ARM64)
    const char* arch = "ARM64";
#else
    const char* arch = "x86/Outro";
#endif

    printf("================ AMBIENTE EXPERIMENTAL (HARDWARE) ================\n");
    printf("Sistema Operacional : %s (%s)\n", so, arch);
    if (nucleos > 0) printf("Threads Logicas CPU : %u\n", nucleos);
    if (ram_gb > 0.0) printf("Memoria RAM Total   : %.2f GB\n", ram_gb);
    printf("Compilador          : GCC %d.%d.%d (-O2 -std=c11)\n",
           __GNUC__, __GNUC_MINOR__, __GNUC_PATCHLEVEL__);
    printf("==================================================================\n");
}

void imprimir_resumo_sbc(const MetricasExecucao* m, const char* nome_estrutura,
                         int vertices, int arestas, int articulacoes,
                         int componentes, int arestas_mst, long custo_mst,
                         int firewalls_guloso, int firewalls_exato) {
    char buf_est[64], buf_tarjan[64], buf_kruskal[64], buf_vc[64], buf_vc_ex[64], buf_pico[64];
    formatar_bytes(m->mem_estrutura_bytes, buf_est, sizeof(buf_est));
    formatar_bytes(m->mem_tarjan_aux_bytes, buf_tarjan, sizeof(buf_tarjan));
    formatar_bytes(m->mem_kruskal_aux_bytes, buf_kruskal, sizeof(buf_kruskal));
    formatar_bytes(m->mem_vc_aux_bytes, buf_vc, sizeof(buf_vc));
    formatar_bytes(m->mem_vc_exato_aux_bytes, buf_vc_ex, sizeof(buf_vc_ex));
    formatar_bytes(m->mem_pico_algoritmos_bytes, buf_pico, sizeof(buf_pico));

    const char* tipo_arvore = (arestas_mst == vertices - 1 && componentes == 1) ? "AGM" : "FGM";

    printf("\n================ RESUMO DA ANALISE (FASE I e II) ================\n");
    printf("Estrutura              : %s\n", nome_estrutura);
    printf("Instancia (|V|, |E|)   : %d vertices, %d arestas (|V|+|E| = %d)\n",
           vertices, arestas, vertices + arestas);
    printf("Componentes Conexas    : %d (%s)\n",
           componentes, (componentes == 1) ? "Grafo Conexo" : "Grafo Desconexo");
    printf("---------------------------------------------------------------\n");
    printf("[Carga + Amostragem]   : %8.3f ms | Estrutura: %s\n",
           m->tempo_carga_ms, buf_est);
    printf("[Fase I  - Tarjan DFS] : %8.3f ms | Aux: %s | Articulacoes: %d\n",
           m->tempo_tarjan_ms, buf_tarjan, articulacoes);
    printf("[Fase II - Kruskal]    : %8.3f ms | Aux: %s | Arestas %s: %d | Custo: %ld\n",
           m->tempo_kruskal_ms, buf_kruskal, tipo_arvore, arestas_mst, custo_mst);
    printf("[Fase II - VC Guloso]  : %8.3f ms | Aux: %s | Firewalls: %d\n",
           m->tempo_vc_guloso_ms, buf_vc, firewalls_guloso);
    if (firewalls_exato >= 0) {
        double razao = (firewalls_exato > 0)
                           ? (double)firewalls_guloso / (double)firewalls_exato
                           : 1.0;
        printf("[Fase II - VC Exato]   : %8.3f ms | Aux: %s | Otimo: %d | Fator: %.2fx\n",
               m->tempo_vc_exato_ms, buf_vc_ex, firewalls_exato, razao);
    } else {
        printf("[Fase II - VC Exato]   :       NA    | Omitido (N > 25)\n");
    }
    printf("---------------------------------------------------------------\n");
    printf("Pico Contabilizado (Estrutura + Auxiliar): %s\n", buf_pico);
    printf("===============================================================\n");
}