CC = gcc
CFLAGS = -Wall -Wextra -Wpedantic -Iinclude

TARGET = minishell
SOURCES = src/main.c src/shell.c src/redirection.c

all: $(TARGET)

$(TARGET): $(SOURCES)
	$(CC) $(CFLAGS) $(SOURCES) -o $(TARGET)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET)

.PHONY: all run clean