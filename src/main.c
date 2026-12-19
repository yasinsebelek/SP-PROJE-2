#include <stdio.h>
#include <unistd.h>
#include "shell.h"

int main(void)
{
    if (isatty(STDIN_FILENO)) {
        printf("=================================\n");
        printf("       CUSTOM MINI SHELL\n");
        printf("=================================\n");
    }

    shell_run();

    return 0;
}
