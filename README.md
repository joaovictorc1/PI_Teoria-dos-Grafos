# Projeto Integrador — Teoria dos Grafos em C
**Tema:** Redes de Computadores e Data Centers (Análise de Vulnerabilidade Topológica e Otimização de Backbone ISP)

---

## 1. Modelagem Matemática do Problema
O sistema modela a topologia lógica de uma rede de roteadores de um provedor de serviços de Internet (ISP) como um grafo não direcionado $G = (V, E)$:
* **Vértices ($V$):** Roteadores da infraestrutura.
* **Arestas ($E$):** Enlaces físicos de comunicação bidirecionais entre roteadores.
* **Pesos ($w: E \to \mathbb{Z}^+$):** Custo relativo de implantação/cabeamento de fibra óptica (atribuídos sinteticamente no intervalo $[1, 100]$ com semente fixa para simulação de custos).

### Fases Implementadas
1. **Fase I — Topologia, Conectividade e Vulnerabilidade (Grafo Não Ponderado):**
   * **Vértices de Articulação (Tarjan DFS Iterativo):** Identifica roteadores críticos cuja falha ou indisponibilidade (ex.: ataque DDoS) aumenta o número de componentes conexas da rede.
   * **Complexidade:** $O(\vert{}V\vert{} + \vert{}E\vert{})$ em Lista de Adjacência e $O(\vert{}V\vert{}^2)$ em Matriz de Adjacência.
   * **Simulação de Indisponibilidade:** Remove um roteador alvo e contabiliza quantos nós da sua componente original perdem conectividade com a sub-rede principal.
2. **Fase II — Otimização e Complexidade (Grafo Ponderado):**
   * **Backbone de Custo Mínimo (Kruskal com Union-Find):** Constrói a **Árvore Geradora Mínima (AGM)** quando $G$ é conexo ($\vert{}E_{AGM}\vert{} = \vert{}V\vert{} - 1$) ou a **Floresta Geradora Mínima (FGM)** quando $G$ possui $C > 1$ componentes ($\vert{}E_{FGM}\vert{} = \vert{}V\vert{} - C$). Complexidade: $O(\vert{}E\vert{}\log\vert{}E\vert{})$.
   * **Alocação Mínima de Firewalls (Cobertura de Vértices / *Vertex Cover*):**
     * *Heurística Gulosa:* Seleciona iterativamente o roteador de maior grau residual até cobrir $100\%$ das arestas ($O(\vert{}V\vert{}^2)$).
     * *Solução Exata (Branch-and-Bound):* Executada para instâncias pequenas ($N \le 25$) para medir o fator de aproximação da heurística.

---

## 2. Dataset Utilizado e Ressalva Metodológica
* **Base padrão:** `CA-GrQc` (SNAP — Stanford Network Analysis Project), contendo $5.242$ vértices (incluindo nós isolados declarados no cabeçalho) e $14.484$ arestas únicas após deduplicação e remoção de auto-laços.
* **Nota sobre domínio:** Embora o `CA-GrQc` seja originalmente uma rede de colaboração científica utilizada como *benchmark* estrutural, o carregador suporta qualquer dataset de topologia real de roteadores/Sistemas Autônomos no formato SNAP (como `as-caida` ou `oregon1`), bastando passá-lo via `--dataset`.

---

## 3. Estrutura do Repositório
```text
├── src/          # Implementações em C11 (grafo, analise_topologica, otimizacao, metricas, main)
├── include/      # Arquivos de cabeçalho (.h)
├── tests/        # Suíte de testes unitários automatizados (test_suite.c)
├── data/         # Datasets de entrada
├── docs/         # Artigo científico SBC (.tex) e CSV de resultados experimentais
└── Makefile      # Automação de compilação, testes e benchmark