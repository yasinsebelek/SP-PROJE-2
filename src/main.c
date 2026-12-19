/*
 * main.c - Program entry point for minishell.
 */
#include <stdio.h>
#include <unistd.h>
#include "shell.h"

int main(void)
{
    /* Print welcome banner only when attached to an interactive terminal. */
    if (isatty(STDIN_FILENO)) {
        printf("=================================\n");
        printf("       CUSTOM MINI SHELL\n");
        printf("=================================\n");
    }

    shell_run();

    return 0;
}
