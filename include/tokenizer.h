/*
 * tokenizer.h - Lexical token types and input tokenization interface.
 */
#ifndef TOKENIZER_H
#define TOKENIZER_H

#define MAX_TOKENS 256

/* Lexical categories emitted by the tokenizer. */
typedef enum {
    TOK_WORD,         /* Regular command name, argument, or filename */
    TOK_REDIR_IN,     /* Input redirection operator: < */
    TOK_REDIR_OUT,    /* Output truncate operator: > */
    TOK_REDIR_APPEND, /* Output append operator: >> */
    TOK_REDIR_DUP     /* Descriptor duplication operator: >& */
} TokenType;

/* Single lexical token along with quote and spacing metadata. */
typedef struct {
    TokenType type;
    char *text;
    int quoted;       /* 1 if any character in this token came from quotes */
    int space_before; /* 1 if separated from the previous token by whitespace */
} Token;

/* Tokenizes input; returns token count, -1 on error, or -2 on unclosed quote. */
int tokenize_input(const char *input, Token *tokens, int *has_redir);

/* Frees all dynamically allocated token strings. */
void free_tokens(Token *tokens, int count);

#endif
