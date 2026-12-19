#ifndef EXECUTOR_H
#define EXECUTOR_H

#include "parser.h"

/*
 * Executes a parsed Command according to its CommandType:
 *  - Shell built-ins   -> Parent Process (with temporary FD save/restore if redirected)
 *  - Project built-ins -> Child Process  (with redirections and stdio flush)
 *  - External commands -> Child Process  (with redirections and execvp)
 *
 * Returns 1 if the shell should terminate (e.g., exit), 0 otherwise.
 */
int execute_command(const Command *cmd);

#endif
