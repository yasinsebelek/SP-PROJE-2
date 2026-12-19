#ifndef TOKENIZER_H
#define TOKENIZER_H

#define MAX_TOKENS 256

typedef enum {
    TOK_WORD,
    TOK_REDIR_IN,     /* <  */
    TOK_REDIR_OUT,    /* >  */
    TOK_REDIR_APPEND, /* >> */
    TOK_REDIR_DUP     /* >& */
} TokenType;

typedef struct {
    TokenType type;
    char *text;
    int quoted;       /* 1 if any character in the token came from quotes */
    int space_before; /* 1 if preceded by whitespace or at start of input */
} Token;

/*
 * Splits an input line into lexical tokens (handling whitespace, single/double quotes,
 * and unquoted redirection delimiters <, >, >>, >&).
 * Sets *has_redir to 1 if any unquoted redirection operator token was encountered.
 * Returns:
 *   >= 0 : number of tokens produced
 *   -1   : resource error (message printed to stderr)
 *   -2   : unclosed quote (caller may read continuation line)
 */
int tokenize_input(const char *input, Token *tokens, int *has_redir);

void free_tokens(Token *tokens, int count);

#endif
