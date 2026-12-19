/*
 * executor.c - Three-way command execution (parent built-in, child built-in, external execvp).
 */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "executor.h"
#include "builtins.h"
#include "redirection.h"

/* Waits for child completion, retrying on EINTR to avoid zombie processes. */
static void wait_for_child(pid_t pid)
{
    int status;
    while (waitpid(pid, &status, 0) == -1) {
        if (errno == EINTR) {
            continue;
        }
        perror("minishell: waitpid");
        return;
    }
}

/* Runs state-changing built-ins in parent, saving/restoring FDs if redirected. */
static int execute_shell_builtin(const Command *cmd)
{
    SavedFd saved[MAX_REDIRECTIONS];
    int saved_count = 0;
    int should_exit = 0;

    if (cmd->redir_count > 0) {
        fflush(stdout);
        fflush(stderr);

        saved_count = save_redirection_fds(cmd->redirs, cmd->redir_count,
                                           saved, MAX_REDIRECTIONS);
        if (saved_count == -1) {
            return 0;
        }

        if (apply_redirections(cmd->redirs, cmd->redir_count) == -1) {
            restore_redirection_fds(saved, saved_count);
            return 0;
        }
    }

    run_shell_builtin(cmd, &should_exit);

    if (cmd->redir_count > 0) {
        restore_redirection_fds(saved, saved_count);
    }

    return should_exit;
}

/* Runs project built-ins in a child process; flushes stdio before fork and before _exit. */
static void execute_project_builtin(const Command *cmd)
{

    fflush(NULL);

    pid_t pid = fork();
    if (pid < 0) {
        perror("minishell: fork");
        return;
    }

    if (pid == 0) {
        if (cmd->redir_count > 0) {
            if (apply_redirections(cmd->redirs, cmd->redir_count) == -1) {
                _exit(1);
            }
        }

        int rc = run_project_builtin(cmd);
        fflush(stdout);
        fflush(stderr);
        _exit(rc);
    }

    wait_for_child(pid);
}

/* Runs external commands in a child process with redirections applied before execvp(). */
static void execute_external(const Command *cmd)
{
    fflush(NULL);

    pid_t pid = fork();
    if (pid < 0) {
        perror("minishell: fork");
        return;
    }

    if (pid == 0) {
        if (cmd->redir_count > 0) {
            if (apply_redirections(cmd->redirs, cmd->redir_count) == -1) {
                _exit(1);
            }
        }

        execvp(cmd->argv[0], (char *const *)cmd->argv);
        if (errno == ENOENT && strchr(cmd->argv[0], '/') == NULL) {
            fprintf(stderr, "minishell: %s: command not found\n", cmd->argv[0]);
        } else {
            fprintf(stderr, "minishell: %s: %s\n", cmd->argv[0], strerror(errno));
        }
        _exit(errno == EACCES ? 126 : 127);
    }

    wait_for_child(pid);
}

/* Dispatches cmd according to CommandType; returns 1 when shell should exit. */
int execute_command(const Command *cmd)
{
    if (is_shell_builtin(cmd->type)) {
        return execute_shell_builtin(cmd);
    }

    if (is_project_builtin(cmd->type)) {
        execute_project_builtin(cmd);
        return 0;
    }

    execute_external(cmd);
    return 0;
}
