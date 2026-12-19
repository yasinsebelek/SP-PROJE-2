/*
 * executor.h - Command execution interface for parent built-ins, child built-ins, and external programs.
 */
#ifndef EXECUTOR_H
#define EXECUTOR_H

#include "parser.h"

/* Executes a parsed command; returns 1 if shell should exit, 0 otherwise. */
int execute_command(const Command *cmd);

#endif
