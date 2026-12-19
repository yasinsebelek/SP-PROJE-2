/*
 * parser.c - Builds Command structures from tokens and classifies built-in vs external commands.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "parser.h"
#include "tokenizer.h"

/* Frees all arguments and redirection filenames inside cmd. */
void free_command(Command *cmd)
{
    for (int i = 0; i < cmd->argc; i++) {
        free(cmd->argv[i]);
        cmd->argv[i] = NULL;
    }
    cmd->argv[0] = NULL;
    cmd->argc = 0;

    free_redirections(cmd->redirs, cmd->redir_count);
    cmd->redir_count = 0;
    cmd->type = CMD_EXTERNAL;
}

/* Maps argv[0] to its corresponding CommandType enum value. */
static CommandType classify_command(const char *name)
{
    if (name == NULL) {
        return CMD_EXTERNAL;
    }

    if (strcmp(name, "cd") == 0) {
        return CMD_CD;
    }
    if (strcmp(name, "exit") == 0) {
        return CMD_EXIT;
    }
    if (strcmp(name, "myumask") == 0) {
        return CMD_MYUMASK;
    }
    if (strcmp(name, "history") == 0) {
        return CMD_HISTORY;
    }

    if (strcmp(name, "man") == 0) {
        return CMD_MAN;
    }
    if (strcmp(name, "myls") == 0) {
        return CMD_MYLS;
    }
    if (strcmp(name, "mydu") == 0) {
        return CMD_MYDU;
    }
    if (strcmp(name, "mylink") == 0) {
        return CMD_MYLINK;
    }
    if (strcmp(name, "mysymlink") == 0) {
        return CMD_MYSYMLINK;
    }
    if (strcmp(name, "myreadlink") == 0) {
        return CMD_MYREADLINK;
    }
    if (strcmp(name, "mychmod") == 0) {
        return CMD_MYCHMOD;
    }
    if (strcmp(name, "myunlink") == 0) {
        return CMD_MYUNLINK;
    }
    if (strcmp(name, "mycat_bench") == 0) {
        return CMD_MYCAT_BENCH;
    }

    return CMD_EXTERNAL;
}

/* Fast path when no redirection exists: transfers token pointers directly into argv. */
static int copy_tokens_as_args(Token *tokens, int token_count, Command *cmd)
{
    if (token_count > MAX_ARGS) {
        fprintf(stderr, "minishell: too many arguments\n");
        return -1;
    }

    for (int i = 0; i < token_count; i++) {
        cmd->argv[i] = tokens[i].text;
        tokens[i].text = NULL;
    }
    cmd->argc = token_count;
    cmd->argv[cmd->argc] = NULL;
    cmd->redir_count = 0;
    return cmd->argc;
}

/* Tokenizes input, separates redirections if present, and classifies cmd->type. */
int parse_command(const char *input, Command *cmd)
{
    Token tokens[MAX_TOKENS];
    int has_redir = 0;
    int token_count;
    int argc;

    cmd->type = CMD_EXTERNAL;
    cmd->argc = 0;
    cmd->argv[0] = NULL;
    cmd->redir_count = 0;

    token_count = tokenize_input(input, tokens, &has_redir);
    if (token_count < 0) {
        return token_count;
    }
    if (token_count == 0) {
        return 0;
    }

    if (!has_redir) {

        argc = copy_tokens_as_args(tokens, token_count, cmd);
        free_tokens(tokens, token_count);
    } else {
        argc = extract_redirections(tokens, token_count,
                                    cmd->argv, MAX_ARGS, &cmd->argc,
                                    cmd->redirs, MAX_REDIRECTIONS, &cmd->redir_count);
        free_tokens(tokens, token_count);
    }

    if (argc > 0) {
        cmd->type = classify_command(cmd->argv[0]);
    }

    return argc;
}
