/*
 * tokenizer.c - Quote-aware lexical scanner producing Token arrays and has_redir flag.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tokenizer.h"

/* Frees all token strings in the array. */
void free_tokens(Token *tokens, int count)
{
    for (int i = 0; i < count; i++) {
        free(tokens[i].text);
        tokens[i].text = NULL;
    }
}

/* Allocates a copy of src[0..len-1] and appends it to the token array. */
static int push_token(Token *tokens, int *count, TokenType type,
                      const char *src, size_t len,
                      int quoted, int space_before)
{
    if (*count >= MAX_TOKENS) {
        fprintf(stderr, "minishell: too many tokens\n");
        return -1;
    }

    char *copy = malloc(len + 1);
    if (copy == NULL) {
        perror("minishell: malloc");
        return -1;
    }

    memcpy(copy, src, len);
    copy[len] = '\0';

    tokens[*count].type = type;
    tokens[*count].text = copy;
    tokens[*count].quoted = quoted;
    tokens[*count].space_before = space_before;
    (*count)++;
    return 0;
}

/* Splits input on whitespace, quotes, and unquoted redirection operators (<, >, >>, >&). */
int tokenize_input(const char *input, Token *tokens, int *has_redir)
{

    char *buf = malloc(strlen(input) + 1);
    size_t buf_len = 0;
    int count = 0;
    char quote = '\0';
    int in_token = 0;
    int had_quote = 0;
    int space_before = 1;
    size_t i = 0;

    if (has_redir != NULL) {
        *has_redir = 0;
    }

    if (buf == NULL) {
        perror("minishell: malloc");
        return -1;
    }

    while (input[i] != '\0') {
        char current = input[i];

        if (quote != '\0') {
            if (current == quote) {
                quote = '\0';
            } else {
                buf[buf_len++] = current;
            }
            in_token = 1;
            i++;
            continue;
        }

        if (current == '\'' || current == '"') {
            quote = current;
            in_token = 1;
            had_quote = 1;
            i++;
            continue;
        }

        if (isspace((unsigned char)current)) {
            if (in_token) {
                if (push_token(tokens, &count, TOK_WORD, buf, buf_len,
                               had_quote, space_before) == -1) {
                    free(buf);
                    free_tokens(tokens, count);
                    return -1;
                }
                buf_len = 0;
                in_token = 0;
                had_quote = 0;
            }
            space_before = 1;
            i++;
            continue;
        }

        if (current == '<' || current == '>') {
            TokenType op_type;
            const char *op_str;
            size_t op_len;

            if (in_token) {
                if (push_token(tokens, &count, TOK_WORD, buf, buf_len,
                               had_quote, space_before) == -1) {
                    free(buf);
                    free_tokens(tokens, count);
                    return -1;
                }
                buf_len = 0;
                in_token = 0;
                had_quote = 0;
                space_before = 0;
            }

            if (current == '<') {
                op_type = TOK_REDIR_IN;
                op_str = "<";
                op_len = 1;
            } else if (input[i + 1] == '>') {
                op_type = TOK_REDIR_APPEND;
                op_str = ">>";
                op_len = 2;
            } else if (input[i + 1] == '&') {
                op_type = TOK_REDIR_DUP;
                op_str = ">&";
                op_len = 2;
            } else {
                op_type = TOK_REDIR_OUT;
                op_str = ">";
                op_len = 1;
            }

            if (push_token(tokens, &count, op_type, op_str, op_len,
                           0, space_before) == -1) {
                free(buf);
                free_tokens(tokens, count);
                return -1;
            }

            if (has_redir != NULL) {
                *has_redir = 1;
            }

            space_before = 0;
            i += op_len;
            continue;
        }

        buf[buf_len++] = current;
        in_token = 1;
        i++;
    }

    if (quote != '\0') {
        free(buf);
        free_tokens(tokens, count);
        return -2;
    }

    if (in_token) {
        if (push_token(tokens, &count, TOK_WORD, buf, buf_len,
                       had_quote, space_before) == -1) {
            free(buf);
            free_tokens(tokens, count);
            return -1;
        }
    }

    free(buf);
    return count;
}
