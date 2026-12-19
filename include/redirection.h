#ifndef REDIRECTION_H
#define REDIRECTION_H

#include "tokenizer.h"

#define MAX_REDIRECTIONS 64

typedef enum {
    REDIR_IN,         /* < file, N< file    */
    REDIR_OUT_TRUNC,  /* > file, N> file    */
    REDIR_OUT_APPEND, /* >> file, N>> file  */
    REDIR_DUP_FD      /* 2>&1, M>&N         */
} RedirType;

typedef struct {
    RedirType type;
    int src_fd;
    int target_fd;
    char *filename;
} Redirection;

typedef struct {
    int orig_fd;
    int backup_fd;
    int was_open;
} SavedFd;

/*
 * Separates redirection operators and targets from command arguments.
 * Populates argv (NULL-terminated) and redirs in left-to-right order.
 * Returns argc (>= 0) on success, or -1 on syntax/resource error.
 */
int extract_redirections(const Token *tokens, int token_count,
                         char **argv, int max_args, int *argc_out,
                         Redirection *redirs, int max_redirs, int *redir_count_out);

/*
 * Applies all redirections in left-to-right order.
 * Returns 0 on success, -1 on error (descriptive message printed to stderr).
 */
int apply_redirections(const Redirection *redirs, int count);

/*
 * Saves original file descriptors that would be affected by redirs (for parent built-ins).
 * Returns number of saved entries (>= 0) on success, -1 on error.
 */
int save_redirection_fds(const Redirection *redirs, int count,
                         SavedFd *saved, int max_saved);

/*
 * Restores file descriptors previously saved by save_redirection_fds().
 */
void restore_redirection_fds(SavedFd *saved, int saved_count);

/*
 * Releases heap-allocated filenames in a Redirection array.
 */
void free_redirections(Redirection *redirs, int count);

#endif
