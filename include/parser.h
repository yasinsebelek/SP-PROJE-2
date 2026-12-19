/*
 * parser.h - Command classification enum, Command struct, and parser interface.
 */
#ifndef PARSER_H
#define PARSER_H

#include "redirection.h"

#define MAX_ARGS 128

/* Identifies how the executor should dispatch a parsed command. */
typedef enum {
    CMD_EXTERNAL,    /* External binary executed via fork() + execvp() */
    CMD_CD,          /* Shell built-in (parent): change working directory */
    CMD_EXIT,        /* Shell built-in (parent): terminate minishell */
    CMD_MYUMASK,     /* Shell built-in (parent): display/set process umask */
    CMD_HISTORY,     /* Shell built-in (parent): display/clear command history */
    CMD_MAN,         /* Project built-in (child): custom manuals + system man */
    CMD_MYLS,        /* Project built-in (child): directory listing (-F) */
    CMD_MYDU,        /* Project built-in (child): recursive logical size (-n) */
    CMD_MYLINK,      /* Project built-in (child): create hard link */
    CMD_MYSYMLINK,   /* Project built-in (child): create symbolic link */
    CMD_MYREADLINK,  /* Project built-in (child): read symbolic link target */
    CMD_MYCHMOD,     /* Project built-in (child): change file permissions */
    CMD_MYUNLINK,    /* Project built-in (child): remove directory entry */
    CMD_MYCAT_BENCH  /* Project built-in (child): 4-method I/O copy benchmark */
} CommandType;

/* Complete parsed command ready for execution. */
typedef struct {
    CommandType type;
    char *argv[MAX_ARGS + 1];
    int argc;
    Redirection redirs[MAX_REDIRECTIONS];
    int redir_count;
} Command;

/* Parses a raw line into Command; returns argc, -1 on error, -2 on unclosed quote. */
int parse_command(const char *input, Command *cmd);

/* Releases all heap memory owned by a Command structure. */
void free_command(Command *cmd);

#endif
