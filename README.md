# PI — Teoria dos Grafos: Análise Topológica e Otimização de Redes ISP

Implementação autoral em **linguagem C (C11)** para modelagem e análise de topologia de roteadores (Tema 2: Redes de Computadores e Data Centers).

## Dataset e Modelagem
* **Base utilizada:** `CA-GrQc` do repositório **SNAP (Stanford Network Analysis Project)** — `5.242` vértices ativos e `14.484` arestas não direcionadas simples (após deduplicação das `28.980` linhas direcionadas e remoção de `12` auto-laços).
* **Pesos (`data/CA-GrQc_com_pesos.txt`):** Custos inteiros sintéticos no intervalo `1..100` gerados de forma reprodutível (`seed=20261026`) para modelar custo de cabeamento de fibra óptica na Fase II (não são custos reais observados).
* **Amostragem de subgrafos ($N$):** Subgrafo induzido via **BFS** a partir do nó de maior grau com remapeamento para índices contínuos `0..N-1`.

## Funcionalidades
* **Fase I:** Lista e Matriz de Adjacência (`RF02`), **Vértices de Articulação via Tarjan (DFS iterativa)** em $O(|V|+|E|)$ e simulação de ataque DDoS.
* **Fase II:** **Árvore/Floresta Geradora Mínima (Kruskal com Union-Find)** e **Cobertura de Vértices (Heurística Gulosa + Exato para $N \le 25$)**.
* **Telemetria (`RF03`):** Tempo em milissegundos (`QueryPerformanceCounter` no Windows / `CLOCK_MONOTONIC` no Linux) e consumo exato de memória em bytes/KB/MB.

## Compilação e Execução

```bash
make
# Execução completa (Lista de Adjacência, 5.242 vértices)
./bin/isp_analyzer
# Execução comparando Matriz de Adjacência com N=1000
./bin/isp_analyzer -n 1000 --estrutura matriz
# Bateria completa do protocolo experimental (exporta CSV para o artigo SBC)
make benchmark
```