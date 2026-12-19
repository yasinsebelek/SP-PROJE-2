/*
 * builtins.h - Built-in classification, dispatch, and shell built-in declarations.
 */
#ifndef BUILTINS_H
#define BUILTINS_H

#include "parser.h"

/* Returns 1 if the command must execute in the parent shell process. */
int is_shell_builtin(CommandType type);

/* Returns 1 if the command is a project built-in executed in a child process. */
int is_project_builtin(CommandType type);

/* Runs a parent-process built-in; sets *should_exit to 1 when exit is invoked. */
int run_shell_builtin(const Command *cmd, int *should_exit);

/* Runs a child-process project built-in and returns its exit status. */
int run_project_builtin(const Command *cmd);

/* Changes working directory via chdir(). */
int cmd_cd(int argc, char *const *argv);

/* Signals the main shell loop to exit cleanly. */
int cmd_exit(int argc, char *const *argv, int *should_exit);

#endif
