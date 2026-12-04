# Projeto Integrador — Teoria dos Grafos em C
**Tema:** Redes de Computadores e Data Centers (Análise de Vulnerabilidade Topológica e Otimização de Backbone ISP)

---

## 1. Modelagem Matemática do Problema
O sistema modela a topologia lógica de uma rede de roteadores de um provedor de serviços de Internet (ISP) como um grafo não direcionado $G = (V, E)$:
* **Vértices ($V$):** Roteadores da infraestrutura.
* **Arestas ($E$):** Enlaces físicos bidirecionais entre roteadores.
* **Pesos ($w: E \to \mathbb{Z}^+$):** Custo relativo de implantação/cabeamento de fibra óptica (atribuídos sinteticamente no intervalo $[1, 100]$ com semente fixa `20261026`).

### Fases Implementadas
1. **Fase I — Topologia, Conectividade e Vulnerabilidade (Grafo Não Ponderado):**
   * **Vértices de Articulação (Tarjan DFS Iterativo):** Identifica roteadores críticos cuja falha ou ataque DDoS particiona a rede. Complexidade: $O(\vert{}V\vert{} + \vert{}E\vert{})$ em Lista de Adjacência e $O(\vert{}V\vert{}^2)$ em Matriz de Adjacência.
   * **Simulação de Indisponibilidade:** Remove um roteador alvo e contabiliza quantos nós da sua componente conexa original ficam isolados da sub-rede principal.
2. **Fase II — Otimização e Complexidade (Grafo Ponderado):**
   * **Backbone de Custo Mínimo (Kruskal com Union-Find):** Constrói a **Árvore Geradora Mínima (AGM)** quando $G$ é conexo ($\vert{}E_{AGM}\vert{} = \vert{}V\vert{} - 1$) ou a **Floresta Geradora Mínima (FGM)** quando $G$ possui $C > 1$ componentes ($\vert{}E_{FGM}\vert{} = \vert{}V\vert{} - C$). Complexidade: $O(\vert{}E\vert{}\log\vert{}E\vert{})$.
   * **Alocação Mínima de Firewalls (Cobertura de Vértices / *Vertex Cover*):**
     * *Heurística Gulosa:* Seleciona iterativamente o roteador de maior grau residual até cobrir $100\%$ das arestas ($O(\vert{}V\vert{}^2)$).
     * *Solução Exata (Branch-and-Bound):* Executada para instâncias pequenas ($N \le 25$) para calcular o fator de aproximação da heurística.

---

## 2. Dataset e Metodologia Experimental
* **Dataset:** `CA-GrQc` (SNAP — Stanford Network Analysis Project), contendo **$5.242$ vértices** (incluindo $1$ vértice isolado declarado no cabeçalho `# Nodes: 5242`) e **$14.484$ arestas únicas** não direcionadas após deduplicação e remoção de $12$ auto-laços.
* **Amostragem para Testes de Estresse (`-n <N>`):** Os subgrafos menores ($N \in \{10, 15, 20, 25, 100, 500, 1000, 2000, 4000\}$) são extraídos via **Busca em Largura (BFS) iniciada a partir do vértice de maior grau**. Essa estratégia garante subgrafos conexos para comparação justa entre AGM e FGM, embora concentre a amostra em regiões mais densas ao redor de *hubs*.
* **Limitações:**
  * A busca exata de *Vertex Cover* é limitada a **$N \le 25$** devido à complexidade exponencial $O(2^k)$; instâncias maiores registram `NA` no CSV.
  * A coluna `mem_pico_estrutura_auxiliar_bytes` contabiliza os bytes alocados pelas estruturas do grafo e vetores auxiliares dos algoritmos monitorados, não o consumo RSS total do processo no sistema operacional.

---

## 3. Estrutura do Repositório
```text
├── src/          # Implementações em C11 (grafo, analise_topologica, otimizacao, metricas, main)
├── include/      # Arquivos de cabeçalho (.h)
├── tests/        # Suíte de testes unitários automatizados (test_suite.c)
├── data/         # Datasets original e ponderado
├── docs/         # Artigo científico SBC (.tex) e resultados experimentais (.csv)
└── Makefile      # Automação de compilação, testes e benchmark


Comandos para rodar o projeto

make clean  Limpar os caches para a compilação no make;
make        Compilar o arquivo para testar e rodar;
make test    Testar se todas as funções estão corretas;
make run     Rodar a função main e rodas a Fase I e II do projeto;
make workbench   Preencher a tabela com os resultados da saída do terminal.
