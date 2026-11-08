#ifndef GRAFO_H
#define GRAFO_H

#include <stdbool.h>

#define MAX_ID 1000000

typedef struct No {
    int destino;
    int peso;
    struct No* proximo;
} No;


typedef struct {
    No* listas_adj[MAX_ID];
    int grau[MAX_ID];
    int num_arestas_lidas;
    int maior_id_lido;
} Grafo;


typedef struct {
    int origem;
    int destino;
    int peso;
} Aresta;

Grafo* inicializar_grafo();
void inserir_aresta(Grafo* g, int u, int v, int peso);
void carregar_grafo(Grafo* g, const char* nome_arquivo);
void liberar_grafo(Grafo* g);

#endif