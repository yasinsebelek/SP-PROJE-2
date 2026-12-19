#ifndef HISTORY_H
#define HISTORY_H

/* Adds a non-empty command line to session history (skips immediate duplicates). */
void history_add(const char *line);

/* Releases all memory held by the session history list. */
void history_free(void);

/*
 * Reads an interactive line using POSIX termios raw mode, supporting:
 *   - Up / Down arrow keys for history navigation
 *   - Left / Right arrow keys for cursor movement
 *   - Backspace / Delete editing
 *   - Ctrl+C (cancel current line) and Ctrl+D (EOF on empty line)
 *
 * Returns:
 *   1  : line read successfully (caller must free *out_line)
 *   0  : EOF reached (*out_line is NULL)
 *  -1  : error (*out_line is NULL)
 */
int read_interactive_line(const char *prompt, char **out_line);

/* Built-in: history [-c] */
int cmd_history(int argc, char *const *argv);

#endif
