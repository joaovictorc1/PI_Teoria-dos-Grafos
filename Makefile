CC = gcc
CFLAGS = -Wall -Wextra -Werror -O2 -std=c11
CPPFLAGS = -Iinclude

SRC_DIR = src
OBJ_DIR = obj
BIN_DIR = bin

SRCS = $(SRC_DIR)/main.c \
       $(SRC_DIR)/metricas.c \
       $(SRC_DIR)/grafo.c \
       $(SRC_DIR)/analise_topologica.c \
       $(SRC_DIR)/otimizacao.c

OBJS = $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(SRCS))

ifeq ($(OS),Windows_NT)
	TARGET = $(BIN_DIR)/isp_analyzer.exe
	RUN_TARGET = $(BIN_DIR)/isp_analyzer.exe
else
	TARGET = $(BIN_DIR)/isp_analyzer
	RUN_TARGET = ./$(TARGET)
endif

ifeq ($(OS),Windows_NT)
ifeq (,$(findstring sh,$(SHELL)))
	MKDIR_P = if not exist "$(1)" mkdir "$(1)"
	CLEAN_CMD = if exist "$(OBJ_DIR)\*.o" del /Q /F "$(OBJ_DIR)\*.o" & if exist "$(TARGET)" del /Q /F "$(TARGET)"
else
	MKDIR_P = mkdir -p $(1)
	CLEAN_CMD = rm -f $(OBJ_DIR)/*.o $(TARGET)
endif
else
	MKDIR_P = mkdir -p $(1)
	CLEAN_CMD = rm -f $(OBJ_DIR)/*.o $(TARGET)
endif

all: $(TARGET)

$(TARGET): $(OBJS)
	@$(call MKDIR_P,$(BIN_DIR))
	$(CC) $(CFLAGS) -o $@ $^ -lm

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	@$(call MKDIR_P,$(OBJ_DIR))
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	$(RUN_TARGET)

benchmark: $(TARGET)
	$(RUN_TARGET) --benchmark --csv docs/resultados_sbc.csv

clean:
	@$(CLEAN_CMD)

.PHONY: all run benchmark clean