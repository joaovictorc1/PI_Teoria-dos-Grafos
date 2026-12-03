CC = gcc
CFLAGS = -Wall -Wextra -Werror -O2 -std=c11
CPPFLAGS = -Iinclude

SRC_CORE = src/grafo.c src/metricas.c src/analise_topologica.c src/otimizacao.c
OBJ_CORE = $(SRC_CORE:src/%.c=obj/%.o)

TARGET = bin/pi_grafos
TEST_TARGET = bin/test_suite

all: $(TARGET)

$(TARGET): $(OBJ_CORE) obj/main.o
	@mkdir -p bin
	$(CC) $(CFLAGS) $^ -o $@

$(TEST_TARGET): $(OBJ_CORE) obj/test_suite.o
	@mkdir -p bin
	$(CC) $(CFLAGS) $^ -o $@

obj/%.o: src/%.c
	@mkdir -p obj
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

obj/test_suite.o: tests/test_suite.c
	@mkdir -p obj
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET) --estrutura lista
	
benchmark: $(TARGET)
	@mkdir -p docs
	./$(TARGET) --benchmark --csv docs/resultados_sbc.csv

test: $(TEST_TARGET)
	./$(TEST_TARGET)

clean:
	rm -rf obj bin

.PHONY: all run benchmark test clean