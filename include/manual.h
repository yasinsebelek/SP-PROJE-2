#ifndef MANUAL_H
#define MANUAL_H

/*
 * Built-in: man [command]
 * Displays built-in manual pages for custom minishell commands.
 * Delegates all other commands (e.g., `man ls`, `man 2 open`) to the system `man`.
 */
int cmd_man(int argc, char *const *argv);

#endif
