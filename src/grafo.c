#include <stdio.h>
#include <stdlib.h>
#include "grafo.h"

Grafo* inicializar_grafo() {
    Grafo* g = (Grafo*) malloc(sizeof(Grafo));
    for (int i = 0; i < MAX_ID; i++) {
        g->listas_adj[i] = NULL;
        g->grau[i] = 0;
    }
    g->num_arestas_lidas = 0;
    g->maior_id_lido = 0;
    return g;
}

void inserir_aresta(Grafo* g, int u, int v, int peso) {
    if (u >= MAX_ID || v >= MAX_ID) {
        printf("ERRO CRÍTICO: Tentativa de inserir ID muito alto (u=%d, v=%d). Aumente o MAX_ID!\n", u, v);
        return;
    }

    No* novo_v = (No*) malloc(sizeof(No));
    novo_v->destino = v;
    novo_v->peso = peso;
    novo_v->proximo = g->listas_adj[u];
    g->listas_adj[u] = novo_v;
    g->grau[u]++;

    No* novo_u = (No*) malloc(sizeof(No));
    novo_u->destino = u;
    novo_u->peso = peso;
    novo_u->proximo = g->listas_adj[v];
    g->listas_adj[v] = novo_u;
    g->grau[v]++;
        if (u > g->maior_id_lido) g->maior_id_lido = u;
        if (v > g->maior_id_lido) g->maior_id_lido = v;
    g->num_arestas_lidas++;
}

void carregar_grafo(Grafo* g, const char* nome_arquivo) {
    FILE* arquivo = fopen(nome_arquivo, "r");
    if (!arquivo) {
        printf("Erro ao abrir %s\n", nome_arquivo);
        return;
    }

    char linha[256];
    while (fgets(linha, sizeof(linha), arquivo)) {
        if (linha[0] == '#') continue; 

        int u, v, peso;
        if (sscanf(linha, "%d %d %d", &u, &v, &peso) == 3) {
            inserir_aresta(g, u, v, peso);
        }
    }
    fclose(arquivo);
}

void liberar_grafo(Grafo* g) {
    for (int i = 0; i < MAX_ID; i++) {
        No* atual = g->listas_adj[i];
        while (atual != NULL) {
            No* temp = atual;
            atual = atual->proximo;
            free(temp);
        }
    }
    free(g);
}