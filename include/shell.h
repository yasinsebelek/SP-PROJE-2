#ifndef SHELL_H
#define SHELL_H

#define MAX_COMMAND_LENGTH 1024
#define MAX_ARGS 128

void shell_run(void);

int parse_command(char *input, char **argv);

void execute_command(char **argv);

#endif
