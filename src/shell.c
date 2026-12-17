#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/wait.h>
#include <errno.h>


#include "shell.h"

/*
 * Ayrıştırılmış argümanları bellekten temizler.
 */
static void free_arguments(char **argv, int argc)
{
    for (int i = 0; i < argc; i++)
    {
        free(argv[i]);
        argv[i] = NULL;
    }
}

/*
 * Komut satırını argümanlara ayırır.
 *
 * Dönüş değerleri:
 *  0  : Boş komut
 *  >0 : Argüman sayısı
 * -1  : Gerçek ayrıştırma hatası
 * -2  : Kapatılmamış tırnak, devam satırı beklenmeli
 */
int parse_command(char *input, char **argv)
{
    char token[MAX_COMMAND_LENGTH];

    int argc = 0;
    int token_len = 0;

    char quote = '\0';
    int in_token = 0;

    size_t i = 0;

    while (input[i] != '\0')
    {
        char current = input[i];

        /*
         * Tırnak içerisindeysek
         */
        if (quote != '\0')
        {
            if (current == quote)
            {
                quote = '\0';
            }
            else
            {
                token[token_len++] = current;
            }

            in_token = 1;
        }

        /*
         * Tırnak içerisinde değilsek
         */
        else
        {
            /*
             * Tek veya çift tırnak başladı
             */
            if (current == '\'' || current == '"')
            {
                quote = current;
                in_token = 1;
            }

            /*
             * Boşluk karakteri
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
             * Normal karakter
             */
            else
            {
                token[token_len++] = current;
                in_token = 1;
            }
        }

        i++;
    }

    /*
     * Tırnak hâlâ açıksa devam satırı beklenmeli.
     */
    if (quote != '\0')
    {
        free_arguments(argv, argc);
        return -2;
    }

    /*
     * Son token varsa argv'ye ekle.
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

    /*
     * Argüman listesinin sonu.
     */
    argv[argc] = NULL;

    return argc;
}

/*
 * Mini-shell ana döngüsü.
 */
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

        if (fgets(line, sizeof(line), stdin) == NULL)
        {
            break;
        }

        line[strcspn(line, "\n")] = '\0';

        snprintf(command, sizeof(command), "%s", line);

        int argc = parse_command(command, argv);

        /*
         * Tırnak kapanmamışsa yeni satır bekle.
         */
        while (argc == -2)
        {
            printf("> ");
            fflush(stdout);

            if (fgets(line, sizeof(line), stdin) == NULL)
            {
                return;
            }

            line[strcspn(line, "\n")] = '\0';

            size_t command_len = strlen(command);
            size_t line_len = strlen(line);

            /*
             * Komut uzunluğu kontrolü.
             */
            if (command_len + line_len + 2 > sizeof(command))
            {
                fprintf(stderr, "Error: Command too long\n");
                break;
            }

            /*
             * Yeni satırı mevcut komuta ekle.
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

        // execvp başarısız olursa buraya gelir.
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
