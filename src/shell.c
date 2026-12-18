#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/wait.h>
#include <errno.h>

#include "shell.h"


static void free_arguments(char **argv, int argc)
{
    for (int i = 0; i < argc; i++)
    {
        free(argv[i]);
        argv[i] = NULL;
    }

    argv[argc] = NULL;
}


/*
 * Reads one input line.
 *
 * Returns:
 *  1: Successful read
 *  0: EOF
 * -1: Input line too long
 */
static int read_input_line(char *buffer, size_t size)
{
    if (fgets(buffer, size, stdin) == NULL)
    {
        return 0;
    }

    if (strchr(buffer, '\n') == NULL)
    {
        int ch = getchar();

        if (ch != '\n' && ch != EOF)
        {
            while ((ch = getchar()) != '\n' && ch != EOF)
                ;

            return -1;
        }
    }

    buffer[strcspn(buffer, "\n")] = '\0';

    return 1;
}


int parse_command(char *input, char **argv)
{
    char token[MAX_COMMAND_LENGTH];

    int argc = 0;
    size_t token_len = 0;

    char quote = '\0';
    int in_token = 0;

    size_t i = 0;

    while (input[i] != '\0')
    {
        char current = input[i];

        if (quote != '\0')
        {
            if (current == quote)
            {
                quote = '\0';
            }
            else
            {
                if (token_len >= sizeof(token) - 1)
                {
                    fprintf(stderr, "Error: Token too long\n");
                    free_arguments(argv, argc);
                    return -1;
                }

                token[token_len++] = current;
            }

            in_token = 1;
        }

        else
        {
            /*
             * Single or double quote started.
             */
            if (current == '\'' || current == '"')
            {
                quote = current;
                in_token = 1;
            }

            /*
             * Whitespace character.
             */
            else if (isspace((unsigned char)current))
            {
                if (in_token)
                {
                    if (argc >= MAX_ARGS)
                    {
                        fprintf(stderr, "Error: Too many arguments\n");
                        free_arguments(argv, argc);
                        return -1;
                    }

                    token[token_len] = '\0';

                    argv[argc] = malloc(token_len + 1);

                    if (argv[argc] == NULL)
                    {
                        perror("malloc");
                        free_arguments(argv, argc);
                        return -1;
                    }

                    memcpy(argv[argc], token, token_len + 1);

                    argc++;

                    token_len = 0;
                    in_token = 0;
                }
            }

            /*
             * Normal character.
             */
            else
            {
                if (token_len >= sizeof(token) - 1)
                {
                    fprintf(stderr, "Error: Token too long\n");
                    free_arguments(argv, argc);
                    return -1;
                }

                token[token_len++] = current;
                in_token = 1;
            }
        }

        i++;
    }

    /*
     * Check for unclosed quotes.
     */
    if (quote != '\0')
    {
        free_arguments(argv, argc);
        return -2;
    }

    /*
     * Add the last token.
     */
    if (in_token)
    {
        if (argc >= MAX_ARGS)
        {
            fprintf(stderr, "Error: Too many arguments\n");
            free_arguments(argv, argc);
            return -1;
        }

        token[token_len] = '\0';

        argv[argc] = malloc(token_len + 1);

        if (argv[argc] == NULL)
        {
            perror("malloc");
            free_arguments(argv, argc);
            return -1;
        }

        memcpy(argv[argc], token, token_len + 1);

        argc++;
    }

    argv[argc] = NULL;

    return argc;
}


void shell_run(void)
{
    char command[MAX_COMMAND_LENGTH];
    char line[MAX_COMMAND_LENGTH];

    char *argv[MAX_ARGS + 1];

    while (1)
    {
        command[0] = '\0';

        printf("minishell> ");
        fflush(stdout);

        /*
         * Read the first input line.
         */
        int input_status = read_input_line(line, sizeof(line));

        if (input_status == 0)
        {
            break;
        }

        if (input_status == -1)
        {
            fprintf(stderr, "Error: Input line too long\n");
            continue;
        }

        snprintf(command, sizeof(command), "%s", line);

        int argc = parse_command(command, argv);

        /*
         * Handle multiline commands.
         */
        while (argc == -2)
        {
            printf("> ");
            fflush(stdout);

            input_status = read_input_line(line, sizeof(line));

            if (input_status == 0)
            {
                return;
            }

            if (input_status == -1)
            {
                fprintf(stderr, "Error: Input line too long\n");
                argc = -1;
                break;
            }

            size_t command_len = strlen(command);
            size_t line_len = strlen(line);

            /*
             * Check available space before appending.
             *
             * Required space:
             * command + newline + new line + null terminator
             */
            if (command_len >= sizeof(command) - 1 ||
                line_len > sizeof(command) - command_len - 2)
            {
                fprintf(stderr, "Error: Command too long\n");
                argc = -1;
                break;
            }

            /*
             * Append the new line.
             */
            command[command_len] = '\n';
            command[command_len + 1] = '\0';

            strcat(command, line);

            argc = parse_command(command, argv);
        }

        if (argc < 0)
        {
            continue;
        }

        if (argc == 0)
        {
            continue;
        }

        execute_command(argv);

        free_arguments(argv, argc);
    }
}


void execute_command(char **argv)
{
    pid_t pid = fork();

    if (pid < 0)
    {
        perror("fork");
        return;
    }

    if (pid == 0)
    {
        // Child process

        execvp(argv[0], argv);

        // execvp fails, execution continues here.
        perror("execvp");
        _exit(127);
    }
    else
    {
        // Parent process

        int status;

        while (waitpid(pid, &status, 0) == -1)
        {
            if (errno == EINTR)
                continue;

            perror("waitpid");
            return;
        }
    }
}
