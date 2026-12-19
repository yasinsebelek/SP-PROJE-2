/*
 * shell_builtins.c - Parent-process implementations of cd and exit.
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "builtins.h"

/* Changes working directory to argv[1] or $HOME via chdir(). */
int cmd_cd(int argc, char *const *argv)
{
    const char *target;

    if (argc > 2) {
        fprintf(stderr, "minishell: cd: too many arguments\n");
        return 1;
    }

    if (argc == 1) {
        target = getenv("HOME");
        if (target == NULL) {
            fprintf(stderr, "minishell: cd: HOME not set\n");
            return 1;
        }
    } else {
        target = argv[1];
    }

    if (chdir(target) == -1) {
        fprintf(stderr, "minishell: cd: %s: %s\n", target, strerror(errno));
        return 1;
    }

    return 0;
}

/* Requests clean shell loop termination via should_exit flag. */
int cmd_exit(int argc, char *const *argv, int *should_exit)
{
    (void)argv;

    if (argc > 1) {
        fprintf(stderr, "minishell: exit: too many arguments\n");
        return 1;
    }

    if (should_exit != NULL) {
        *should_exit = 1;
    }
    return 0;
}
