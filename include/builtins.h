#ifndef BUILTINS_H
#define BUILTINS_H

#include "parser.h"

/* Returns 1 if cmd_type must run in the Parent Process (cd, exit, myumask). */
int is_shell_builtin(CommandType type);

/* Returns 1 if cmd_type is a project built-in that runs in a Child Process. */
int is_project_builtin(CommandType type);

/* Dispatches a parent-process built-in. Sets *should_exit to 1 on exit. */
int run_shell_builtin(const Command *cmd, int *should_exit);

/* Dispatches a child-process project built-in. Returns exit status (0 on success). */
int run_project_builtin(const Command *cmd);

/* Shell built-in implementations (src/builtins/shell_builtins.c) */
int cmd_cd(int argc, char *const *argv);
int cmd_exit(int argc, char *const *argv, int *should_exit);

#endif
