/*
 * shell.c - Interactive/piped REPL loop, dynamic line reading, and multi-line quote handling.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "shell.h"
#include "history.h"
#include "parser.h"
#include "executor.h"

#define INITIAL_LINE_CAPACITY 1024

/* Reads a full line from non-interactive stdin, growing via realloc() from 1024 B. */
static int read_input_line(char **out_line)
{
    size_t capacity = INITIAL_LINE_CAPACITY;
    size_t len = 0;
    char *buffer = malloc(capacity);

    *out_line = NULL;
    if (buffer == NULL) {
        perror("minishell: malloc");
        return -1;
    }

    while (1) {
        if (fgets(buffer + len, (int)(capacity - len), stdin) == NULL) {
            if (len == 0) {
                free(buffer);
                return 0;
            }
            break;
        }

        len += strlen(buffer + len);
        if (len > 0 && buffer[len - 1] == '\n') {
            buffer[len - 1] = '\0';
            break;
        }

        if (len + 1 >= capacity) {
            size_t new_capacity = capacity * 2;
            /* Use a temporary pointer so buffer is not leaked if realloc() fails. */
            char *grown = realloc(buffer, new_capacity);
            if (grown == NULL) {
                int ch;
                perror("minishell: realloc");
                free(buffer);
                while ((ch = getchar()) != '\n' && ch != EOF) {

                }
                return -1;
            }
            buffer = grown;
            capacity = new_capacity;
        }
    }

    *out_line = buffer;
    return 1;
}

/* Selects termios line editor for terminals or dynamic fgets() for pipes/files. */
static int read_next_line(int interactive, const char *prompt, char **out_line)
{
    if (interactive) {
        return read_interactive_line(prompt, out_line);
    }
    return read_input_line(out_line);
}

/* Appends a continuation line separated by '\n' for multi-line quoted commands. */
static int append_continuation_line(char **command, const char *line)
{
    size_t cmd_len = strlen(*command);
    size_t line_len = strlen(line);
    char *grown = realloc(*command, cmd_len + line_len + 2);
    if (grown == NULL) {
        perror("minishell: realloc");
        return -1;
    }

    grown[cmd_len] = '\n';
    memcpy(grown + cmd_len + 1, line, line_len + 1);
    *command = grown;
    return 0;
}

/* Main shell loop: read input, parse into Command, execute, and free resources. */
void shell_run(void)
{
    Command cmd;
    int interactive = isatty(STDIN_FILENO);

    while (1) {
        char *command = NULL;

        int input_status = read_next_line(interactive, "minishell> ", &command);
        if (input_status == 0) {
            break;
        }
        if (input_status == -1) {
            continue;
        }

        int argc = parse_command(command, &cmd);

        while (argc == -2) {
            char *next_line = NULL;

            input_status = read_next_line(interactive, "> ", &next_line);
            if (input_status == 0) {
                fprintf(stderr, "minishell: syntax error: unclosed quote\n");
                free(command);
                history_free();
                return;
            }
            if (input_status == -1) {
                argc = -1;
                break;
            }

            if (append_continuation_line(&command, next_line) == -1) {
                free(next_line);
                argc = -1;
                break;
            }

            free(next_line);
            argc = parse_command(command, &cmd);
        }

        history_add(command);
        free(command);

        if (argc <= 0) {
            continue;
        }

        int should_exit = execute_command(&cmd);
        free_command(&cmd);

        if (should_exit) {
            break;
        }
    }

    history_free();
}
