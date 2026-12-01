#ifndef GRAFO_H
#define GRAFO_H

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    ESTRUTURA_LISTA = 0,
    ESTRUTURA_MATRIZ = 1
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
    No** listas_adj;     /* Usado quando tipo == ESTRUTURA_LISTA */
    int* matriz_adj;     /* Usado quando tipo == ESTRUTURA_MATRIZ (0 = sem aresta, >0 = peso) */
    int* grau;
    int* id_original;    /* Mapeia indice interno [0..V-1] -> ID real do dataset SNAP */
    size_t bytes_alocados;
} Grafo;

/* Carrega dataset SNAP (com ou sem coluna de peso), deduplica arestas,
 * remapeia IDs para [0..V-1] e extrai subgrafo induzido via BFS se max_vertices > 0. */
Grafo* carregar_grafo_dataset(const char* nome_arquivo, TipoEstrutura tipo,
                              int max_vertices, bool permitir_matriz_grande);

void liberar_grafo(Grafo* g);

/* Auxiliar para buscar ID interno a partir do ID SNAP original (-1 se nao existir) */
int buscar_indice_por_id_original(const Grafo* g, int id_snap);

/* Extrai lista de arestas unicas (u < v) a partir da representacao ativa (Lista ou Matriz) */
Aresta* extrair_arestas_unicas(const Grafo* g, int* qtd_out);

#endif