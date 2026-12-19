#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "shell.h"
#include "parser.h"
#include "executor.h"

#define INITIAL_LINE_CAPACITY 1024

/*
 * Reads a full line from stdin, starting with INITIAL_LINE_CAPACITY (1024 bytes)
 * and doubling capacity with realloc() whenever the line is longer.
 * Returns:
 *   1  : line read successfully (caller must free *out_line)
 *   0  : EOF reached with no characters read (*out_line is NULL)
 *  -1  : memory allocation error (*out_line is NULL)
 */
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
            char *grown = realloc(buffer, new_capacity);
            if (grown == NULL) {
                int ch;
                perror("minishell: realloc");
                free(buffer);
                while ((ch = getchar()) != '\n' && ch != EOF) {
                    /* Discard remaining characters on allocation failure. */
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

void shell_run(void)
{
    Command cmd;
    int interactive = isatty(STDIN_FILENO);

    while (1) {
        char *command = NULL;

        if (interactive) {
            printf("minishell> ");
            fflush(stdout);
        }

        int input_status = read_input_line(&command);
        if (input_status == 0) {
            if (interactive) {
                printf("\n");
            }
            break;
        }
        if (input_status == -1) {
            continue;
        }

        int argc = parse_command(command, &cmd);

        while (argc == -2) {
            char *next_line = NULL;

            if (interactive) {
                printf("> ");
                fflush(stdout);
            }

            input_status = read_input_line(&next_line);
            if (input_status == 0) {
                fprintf(stderr, "minishell: syntax error: unclosed quote\n");
                free(command);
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
}
