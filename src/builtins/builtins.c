/*
 * builtins.c - Routes parent shell built-ins and child project built-ins by CommandType.
 */
#include <stdio.h>
#include "builtins.h"
#include "history.h"
#include "manual.h"
#include "dir_manager.h"
#include "file_ops.h"
#include "benchmark.h"

/* Returns 1 for built-ins that modify parent shell state (cd, exit, myumask, history). */
int is_shell_builtin(CommandType type)
{
    return type == CMD_CD ||
           type == CMD_EXIT ||
           type == CMD_MYUMASK ||
           type == CMD_HISTORY;
}

/* Returns 1 for project built-ins executed inside a forked child process. */
int is_project_builtin(CommandType type)
{
    return type == CMD_MAN ||
           type == CMD_MYLS ||
           type == CMD_MYDU ||
           type == CMD_MYLINK ||
           type == CMD_MYSYMLINK ||
           type == CMD_MYREADLINK ||
           type == CMD_MYCHMOD ||
           type == CMD_MYUNLINK ||
           type == CMD_MYCAT_BENCH;
}

/* Dispatches a parent-process shell built-in. */
int run_shell_builtin(const Command *cmd, int *should_exit)
{
    switch (cmd->type) {
    case CMD_CD:
        return cmd_cd(cmd->argc, cmd->argv);
    case CMD_EXIT:
        return cmd_exit(cmd->argc, cmd->argv, should_exit);
    case CMD_MYUMASK:
        return cmd_myumask(cmd->argc, cmd->argv);
    case CMD_HISTORY:
        return cmd_history(cmd->argc, cmd->argv);
    default:
        fprintf(stderr, "minishell: internal error: unknown shell built-in\n");
        return 1;
    }
}

/* Dispatches a child-process project built-in. */
int run_project_builtin(const Command *cmd)
{
    switch (cmd->type) {
    case CMD_MAN:
        return cmd_man(cmd->argc, cmd->argv);
    case CMD_MYLS:
        return cmd_myls(cmd->argc, cmd->argv);
    case CMD_MYDU:
        return cmd_mydu(cmd->argc, cmd->argv);
    case CMD_MYLINK:
        return cmd_mylink(cmd->argc, cmd->argv);
    case CMD_MYSYMLINK:
        return cmd_mysymlink(cmd->argc, cmd->argv);
    case CMD_MYREADLINK:
        return cmd_myreadlink(cmd->argc, cmd->argv);
    case CMD_MYCHMOD:
        return cmd_mychmod(cmd->argc, cmd->argv);
    case CMD_MYUNLINK:
        return cmd_myunlink(cmd->argc, cmd->argv);
    case CMD_MYCAT_BENCH:
        return cmd_mycat_bench(cmd->argc, cmd->argv);
    default:
        fprintf(stderr, "minishell: internal error: unknown project built-in\n");
        return 1;
    }
}
