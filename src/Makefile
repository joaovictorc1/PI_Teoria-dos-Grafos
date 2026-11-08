CC = gcc
CFLAGS = -Wall -Wextra -Werror -std=c11
CPPFLAGS = -I.
TARGET = main


SRC = main.c grafo.c otimizacao.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $(TARGET) $(SRC) -lm

clean:
	rm -f $(TARGET) $(TARGET).exe *.o

run: $(TARGET)
	./$(TARGET)

.PHONY: all clean run