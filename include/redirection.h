/*
 * redirection.h - File descriptor redirection types and execution interface.
 */
#ifndef REDIRECTION_H
#define REDIRECTION_H

#include "tokenizer.h"

#define MAX_REDIRECTIONS 64

/* Supported POSIX redirection operations. */
typedef enum {
    REDIR_IN,         /* Open file for reading on src_fd (<, N<) */
    REDIR_OUT_TRUNC,  /* Open/truncate file for writing on src_fd (>, N>) */
    REDIR_OUT_APPEND, /* Open/append file for writing on src_fd (>>, N>>) */
    REDIR_DUP_FD      /* Duplicate target_fd onto src_fd (2>&1, M>&N) */
} RedirType;

/* Parsed redirection entry applied in left-to-right order. */
typedef struct {
    RedirType type;
    int src_fd;
    int target_fd;
    char *filename;
} Redirection;

/* Backup record used to restore parent FDs after redirected shell built-ins. */
typedef struct {
    int orig_fd;
    int backup_fd;
    int was_open;
} SavedFd;

/* Separates redirections from command arguments; returns argc or -1 on error. */
int extract_redirections(const Token *tokens, int token_count,
                         char **argv, int max_args, int *argc_out,
                         Redirection *redirs, int max_redirs, int *redir_count_out);

/* Applies redirections left-to-right using open(), dup2(), and close(). */
int apply_redirections(const Redirection *redirs, int count);

/* Saves parent FDs that will be modified by redirs; returns count or -1. */
int save_redirection_fds(const Redirection *redirs, int count,
                         SavedFd *saved, int max_saved);

/* Restores previously saved parent FDs and closes backup descriptors. */
void restore_redirection_fds(SavedFd *saved, int saved_count);

/* Frees dynamically allocated filenames in a redirection array. */
void free_redirections(Redirection *redirs, int count);

#endif
