#include <stdio.h>
#include <stdlib.h>
#include <time.h> 
#include "grafo.h"
#include "otimizacao.h"

int main() {
printf("Inicializando o Grafo (Fase II)...\n");
    Grafo* rede_isp = inicializar_grafo();
    

    carregar_grafo(rede_isp, "CA-GrQc_com_pesos.txt"); 
    

    if (rede_isp->num_arestas_lidas == 0) {
        printf("FALHA CRITICA: Grafo vazio. Verifique se o arquivo CA-GrQc_com_pesos.txt esta na mesma pasta do executavel!\n");
        liberar_grafo(rede_isp);
        return 1; 
    }
    
    printf("Grafo carregado com sucesso! Total de conexoes lidas: %d\n", rede_isp->num_arestas_lidas);


    clock_t inicio_kruskal = clock();
    projetar_backbone_kruskal(rede_isp);
    clock_t fim_kruskal = clock();
    double tempo_kruskal = ((double)(fim_kruskal - inicio_kruskal) / CLOCKS_PER_SEC) * 1000.0;
    printf("-> Tempo Kruskal: %.2f ms\n", tempo_kruskal);

    clock_t inicio_fw = clock();
    alocar_firewalls_guloso(rede_isp);
    clock_t fim_fw = clock();
    double tempo_fw = ((double)(fim_fw - inicio_fw) / CLOCKS_PER_SEC) * 1000.0;
    printf("-> Tempo Heuristica Firewalls: %.2f ms\n", tempo_fw);


    liberar_grafo(rede_isp);
    return 0;
}