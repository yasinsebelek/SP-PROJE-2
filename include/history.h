/*
 * history.h - Session command history and POSIX termios interactive line editor.
 */
#ifndef HISTORY_H
#define HISTORY_H

/* Appends a non-empty command line to history (skips consecutive duplicates). */
void history_add(const char *line);

/* Frees all stored history entries. */
void history_free(void);

/* Reads an interactive line supporting Up/Down history, Left/Right, and Backspace. */
int read_interactive_line(const char *prompt, char **out_line);

/* Built-in history [-c] command. */
int cmd_history(int argc, char *const *argv);

#endif
