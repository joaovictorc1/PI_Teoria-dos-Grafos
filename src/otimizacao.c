#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "otimizacao.h"


int buscar_raiz(int i, int* pai) {
    if (pai[i] == i) return i;
    return pai[i] = buscar_raiz(pai[i], pai);
}

void unir(int i, int j, int* pai, int* rank) {
    int raiz_i = buscar_raiz(i, pai);
    int raiz_j = buscar_raiz(j, pai);
    if (rank[raiz_i] < rank[raiz_j]) pai[raiz_i] = raiz_j;
    else if (rank[raiz_i] > rank[raiz_j]) pai[raiz_j] = raiz_i;
    else { pai[raiz_j] = raiz_i; rank[raiz_i]++; }
}

int comparar_arestas(const void* a, const void* b) {
    return ((Aresta*)a)->peso - ((Aresta*)b)->peso;
}

void projetar_backbone_kruskal(Grafo* g) {
    Aresta* todas_arestas = (Aresta*) malloc(g->num_arestas_lidas * sizeof(Aresta));
    int idx = 0;

    int limite_real = g->maior_id_lido + 1;
    for (int i = 0; i < limite_real; i++) {
        No* temp = g->listas_adj[i];
        while (temp != NULL) {
            if (i < temp->destino) { 
                todas_arestas[idx++] = (Aresta){i, temp->destino, temp->peso};
            }
            temp = temp->proximo;
        }
    }

    qsort(todas_arestas, idx, sizeof(Aresta), comparar_arestas);

    int* pai = malloc(MAX_ID * sizeof(int));
    int* rank = calloc(MAX_ID, sizeof(int));
    for (int i = 0; i < MAX_ID; i++) pai[i] = i;

    long custo_total = 0;
    int arestas_backbone = 0;

    for (int i = 0; i < idx; i++) {
        int u = todas_arestas[i].origem;
        int v = todas_arestas[i].destino;
        if (buscar_raiz(u, pai) != buscar_raiz(v, pai)) {
            unir(u, v, pai, rank);
            custo_total += todas_arestas[i].peso;
            arestas_backbone++;
        }
    }

    printf("\n--- PROJETO DE BACKBONE (KRUSKAL) ---\n");
    printf("Conexoes estabelecidas: %d\n", arestas_backbone);
    printf("Custo financeiro total da fibra: %ld\n", custo_total);

    free(todas_arestas);
    free(pai);
    free(rank);
}



    bool validar_cobertura_firewalls(Grafo* g, bool* firewall_instalado, int limite_real) {
    for (int u = 0; u < limite_real; u++) {
        No* temp = g->listas_adj[u];
        while (temp != NULL) {
            int v = temp->destino;
            if (!firewall_instalado[u] && !firewall_instalado[v]) {
                printf("FALHA NA VALIDACAO: Conexao entre %d e %d desprotegida!\n", u, v);
                return false;
            }
            temp = temp->proximo;
        }
    }
    printf("VALIDACAO OK: 100%% das conexoes estao monitoradas por firewalls.\n");
    return true;
}

void alocar_firewalls_guloso(Grafo* g) {

    int limite_real = 0;
    for (int i = 0; i < MAX_ID; i++) {
        if (g->grau[i] > 0) {
            limite_real = i;
        }
    }
    limite_real++; 

    bool* firewall_instalado = calloc(limite_real, sizeof(bool));
    int* grau_atual = malloc(limite_real * sizeof(int));
    

    memcpy(grau_atual, g->grau, limite_real * sizeof(int));

    int total_firewalls = 0;
    
    while(1) {
        int maior_grau = 0;
        int roteador_escolhido = -1;

        for (int i = 0; i < limite_real; i++) {
            if (!firewall_instalado[i] && grau_atual[i] > maior_grau) {
                maior_grau = grau_atual[i];
                roteador_escolhido = i;
            }
        }
        
        if (roteador_escolhido == -1 || maior_grau == 0) break;
        
        firewall_instalado[roteador_escolhido] = true;
        total_firewalls++;
        
        No* temp = g->listas_adj[roteador_escolhido];
        while (temp != NULL) {
            int vizinho = temp->destino;
            if (!firewall_instalado[vizinho]) {
                grau_atual[vizinho]--;
            }
            temp = temp->proximo;
        }
        grau_atual[roteador_escolhido] = 0;
    }

    printf("\n--- ALLOCACAO DE FIREWALLS (VERTEX COVER) ---\n");
    printf("Total de roteadores precisando de Firewall: %d\n", total_firewalls);
    validar_cobertura_firewalls(g, firewall_instalado, limite_real);
    free(firewall_instalado);
    free(grau_atual);
}
