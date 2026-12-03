#ifndef GRAFO_H
#define GRAFO_H

#include <stddef.h>
#include <stdbool.h>

typedef enum {
    ESTRUTURA_LISTA,
    ESTRUTURA_MATRIZ
} TipoEstrutura;

typedef struct No {
    int destino;
    int peso;
    struct No* proximo;
} No;

typedef struct {
    int origem;
    int destino;
    int peso;
} Aresta;

typedef struct {
    TipoEstrutura tipo;
    int num_vertices;
    int num_arestas;
    No** listas_adj;
    int* matriz_adj;
    int* grau;
    int* id_original;
    size_t bytes_alocados;
} Grafo;

Grafo* criar_grafo_vazio(TipoEstrutura tipo, int num_vertices, bool permitir_matriz_grande);
bool inserir_aresta(Grafo* g, int u, int v, int peso);
Grafo* carregar_grafo_dataset(const char* nome_arquivo, TipoEstrutura tipo,
                              int max_vertices, bool permitir_matriz_grande);
void liberar_grafo(Grafo* g);
int buscar_indice_por_id_original(const Grafo* g, int id_snap);
Aresta* extrair_arestas_unicas(const Grafo* g, int* qtd_out);

#endif