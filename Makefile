CC = gcc
CFLAGS = -Wall -Wextra -Wpedantic -Iinclude

TARGET = minishell
SOURCES = src/main.c \
          src/shell/shell.c \
          src/shell/history.c \
          src/parser/tokenizer.c \
          src/parser/parser.c \
          src/executor/executor.c \
          src/executor/redirection.c \
          src/builtins/builtins.c \
          src/builtins/shell_builtins.c \
          src/builtins/manual.c \
          src/builtins/dir_manager.c \
          src/builtins/file_ops.c \
          src/benchmark/benchmark.c

OBJECTS = $(SOURCES:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) $(OBJECTS) -o $(TARGET)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET) $(OBJECTS)

.PHONY: all run clean
