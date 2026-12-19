#ifndef PARSER_H
#define PARSER_H

#include "redirection.h"

#define MAX_ARGS 128

typedef enum {
    CMD_EXTERNAL,
    /* Shell built-ins (executed in Parent Process) */
    CMD_CD,
    CMD_EXIT,
    CMD_MYUMASK,
    CMD_HISTORY,
    /* Project built-ins (executed in Child Process) */
    CMD_MAN,
    CMD_MYLS,
    CMD_MYDU,
    CMD_MYLINK,
    CMD_MYSYMLINK,
    CMD_MYREADLINK,
    CMD_MYCHMOD,
    CMD_MYUNLINK,
    CMD_MYCAT_BENCH
} CommandType;

typedef struct {
    CommandType type;
    char *argv[MAX_ARGS + 1];
    int argc;
    Redirection redirs[MAX_REDIRECTIONS];
    int redir_count;
} Command;

/*
 * Tokenizes and parses an input line into a Command structure.
 * Skips redirection extraction entirely when no unquoted redirection operator exists.
 * Returns:
 *   >= 0 : argc (0 for empty/whitespace-only line)
 *   -1   : syntax or resource error
 *   -2   : unclosed quote
 */
int parse_command(const char *input, Command *cmd);

void free_command(Command *cmd);

#endif
