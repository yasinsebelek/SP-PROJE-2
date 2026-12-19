/*
 * redirection.c - Redirection token extraction, open()/dup2()/close() engine, and parent FD backup.
 */
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "redirection.h"

static char *dup_string(const char *src)
{
    size_t len = strlen(src);
    char *copy = malloc(len + 1);
    if (copy == NULL) {
        perror("minishell: malloc");
        return NULL;
    }
    memcpy(copy, src, len + 1);
    return copy;
}

static int is_redir_token(const Token *t)
{
    return t->type != TOK_WORD;
}

/* Parses a non-negative integer FD; returns 1 if valid, 0 if non-numeric, -1 on overflow. */
static int parse_fd_number(const char *str, int *out_fd)
{
    long val = 0;

    if (str[0] == '\0') {
        return 0;
    }

    for (size_t i = 0; str[i] != '\0'; i++) {
        if (!isdigit((unsigned char)str[i])) {
            return 0;
        }
        val = val * 10 + (str[i] - '0');
        if (val > INT_MAX) {
            return -1;
        }
    }

    *out_fd = (int)val;
    return 1;
}

static void cleanup_partial(char **argv, int argc,
                            Redirection *redirs, int redir_count)
{
    for (int i = 0; i < argc; i++) {
        free(argv[i]);
        argv[i] = NULL;
    }
    argv[0] = NULL;
    free_redirections(redirs, redir_count);
}

/* Separates <, >, >>, 2>, 2>&1, and N> operators from argv and validates syntax. */
int extract_redirections(const Token *tokens, int token_count,
                         char **argv, int max_args, int *argc_out,
                         Redirection *redirs, int max_redirs, int *redir_count_out)
{
    int argc = 0;
    int redir_count = 0;

    argv[0] = NULL;
    *argc_out = 0;
    *redir_count_out = 0;

    for (int i = 0; i < token_count; i++) {
        int has_explicit_fd = 0;
        int src_fd = STDOUT_FILENO;

        if (i + 1 < token_count &&
            is_redir_token(&tokens[i + 1]) &&
            !tokens[i + 1].space_before &&
            !tokens[i].quoted) {
            int parsed_fd = -1;
            int fd_status = parse_fd_number(tokens[i].text, &parsed_fd);

            if (fd_status == -1) {
                fprintf(stderr, "minishell: syntax error: file descriptor out of range\n");
                cleanup_partial(argv, argc, redirs, redir_count);
                return -1;
            }
            if (fd_status == 1) {
                has_explicit_fd = 1;
                src_fd = parsed_fd;
                i++;
            }
        }

        if (is_redir_token(&tokens[i])) {
            TokenType op_type = tokens[i].type;
            const Token *next;

            if (!has_explicit_fd) {
                src_fd = (op_type == TOK_REDIR_IN) ? STDIN_FILENO : STDOUT_FILENO;
            }

            if (i + 1 >= token_count) {
                if (op_type == TOK_REDIR_DUP) {
                    fprintf(stderr, "minishell: syntax error: expected file descriptor after '>&'\n");
                } else {
                    fprintf(stderr, "minishell: syntax error: expected filename after redirection\n");
                }
                cleanup_partial(argv, argc, redirs, redir_count);
                return -1;
            }

            next = &tokens[i + 1];
            if (is_redir_token(next)) {
                fprintf(stderr, "minishell: syntax error: unexpected redirection operator\n");
                cleanup_partial(argv, argc, redirs, redir_count);
                return -1;
            }

            if (redir_count >= max_redirs) {
                fprintf(stderr, "minishell: too many redirections\n");
                cleanup_partial(argv, argc, redirs, redir_count);
                return -1;
            }

            if (op_type == TOK_REDIR_DUP) {
                int target_fd = -1;
                if (next->quoted || parse_fd_number(next->text, &target_fd) != 1) {
                    fprintf(stderr, "minishell: syntax error: invalid file descriptor after '>&'\n");
                    cleanup_partial(argv, argc, redirs, redir_count);
                    return -1;
                }

                redirs[redir_count].type = REDIR_DUP_FD;
                redirs[redir_count].src_fd = src_fd;
                redirs[redir_count].target_fd = target_fd;
                redirs[redir_count].filename = NULL;
                redir_count++;
            } else {
                RedirType type;
                char *fname;

                if (op_type == TOK_REDIR_IN) {
                    type = REDIR_IN;
                } else if (op_type == TOK_REDIR_OUT) {
                    type = REDIR_OUT_TRUNC;
                } else {
                    type = REDIR_OUT_APPEND;
                }

                fname = dup_string(next->text);
                if (fname == NULL) {
                    cleanup_partial(argv, argc, redirs, redir_count);
                    return -1;
                }

                redirs[redir_count].type = type;
                redirs[redir_count].src_fd = src_fd;
                redirs[redir_count].target_fd = -1;
                redirs[redir_count].filename = fname;
                redir_count++;
            }

            i++;
            continue;
        }

        if (argc >= max_args) {
            fprintf(stderr, "minishell: too many arguments\n");
            cleanup_partial(argv, argc, redirs, redir_count);
            return -1;
        }

        argv[argc] = dup_string(tokens[i].text);
        if (argv[argc] == NULL) {
            cleanup_partial(argv, argc, redirs, redir_count);
            return -1;
        }
        argc++;
    }

    if (argc == 0 && redir_count > 0) {
        fprintf(stderr, "minishell: syntax error: missing command before redirection\n");
        cleanup_partial(argv, argc, redirs, redir_count);
        return -1;
    }

    argv[argc] = NULL;
    *argc_out = argc;
    *redir_count_out = redir_count;
    return argc;
}

/* Applies redirections sequentially from left to right via open(), dup2(), and close(). */
int apply_redirections(const Redirection *redirs, int count)
{
    for (int i = 0; i < count; i++) {
        const Redirection *r = &redirs[i];

        if (r->type == REDIR_DUP_FD) {
            if (dup2(r->target_fd, r->src_fd) == -1) {
                fprintf(stderr, "minishell: dup2(%d, %d): %s\n",
                        r->target_fd, r->src_fd, strerror(errno));
                return -1;
            }
        } else {
            int flags;
            int fd;

            if (r->type == REDIR_IN) {
                flags = O_RDONLY;
            } else if (r->type == REDIR_OUT_TRUNC) {
                flags = O_WRONLY | O_CREAT | O_TRUNC;
            } else {
                flags = O_WRONLY | O_CREAT | O_APPEND;
            }

            fd = open(r->filename, flags, 0644);
            if (fd == -1) {
                fprintf(stderr, "minishell: %s: %s\n",
                        r->filename, strerror(errno));
                return -1;
            }

            if (dup2(fd, r->src_fd) == -1) {
                fprintf(stderr, "minishell: dup2(%d, %d): %s\n",
                        fd, r->src_fd, strerror(errno));
                close(fd);
                return -1;
            }

            /* Do not close the descriptor if open() already returned target src_fd (e.g., 3>). */
            if (fd != r->src_fd) {
                if (close(fd) == -1) {
                    perror("minishell: close");
                    return -1;
                }
            }
        }
    }

    return 0;
}

static int already_saved(const SavedFd *saved, int saved_count, int orig_fd)
{
    for (int i = 0; i < saved_count; i++) {
        if (saved[i].orig_fd == orig_fd) {
            return 1;
        }
    }
    return 0;
}

/* Backs up parent FDs at >= 64 (F_DUPFD) so redirected shell built-ins can be restored. */
int save_redirection_fds(const Redirection *redirs, int count,
                         SavedFd *saved, int max_saved)
{
    int saved_count = 0;

    for (int i = 0; i < count; i++) {
        int orig_fd = redirs[i].src_fd;
        int backup_fd;

        if (already_saved(saved, saved_count, orig_fd)) {
            continue;
        }

        if (saved_count >= max_saved) {
            fprintf(stderr, "minishell: too many redirected file descriptors\n");
            restore_redirection_fds(saved, saved_count);
            return -1;
        }

        backup_fd = fcntl(orig_fd, F_DUPFD, 64);
        if (backup_fd == -1 && errno != EBADF) {
            backup_fd = dup(orig_fd);
        }

        if (backup_fd == -1) {
            if (errno == EBADF) {
                saved[saved_count].orig_fd = orig_fd;
                saved[saved_count].backup_fd = -1;
                saved[saved_count].was_open = 0;
                saved_count++;
            } else {
                perror("minishell: dup");
                restore_redirection_fds(saved, saved_count);
                return -1;
            }
        } else {
            saved[saved_count].orig_fd = orig_fd;
            saved[saved_count].backup_fd = backup_fd;
            saved[saved_count].was_open = 1;
            saved_count++;
        }
    }

    return saved_count;
}

/* Restores backed-up parent FDs and closes descriptors that were previously closed. */
void restore_redirection_fds(SavedFd *saved, int saved_count)
{
    fflush(stdout);
    fflush(stderr);

    for (int i = 0; i < saved_count; i++) {
        if (saved[i].was_open) {
            if (dup2(saved[i].backup_fd, saved[i].orig_fd) == -1) {
                perror("minishell: dup2");
            }
            close(saved[i].backup_fd);
        } else {
            close(saved[i].orig_fd);
        }
    }
}

/* Releases heap-allocated filenames in redirs. */
void free_redirections(Redirection *redirs, int count)
{
    for (int i = 0; i < count; i++) {
        free(redirs[i].filename);
        redirs[i].filename = NULL;
    }
}
