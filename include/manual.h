/*
 * manual.h - Built-in manual pages with fallback to system man(1).
 */
#ifndef MANUAL_H
#define MANUAL_H

/* Displays built-in documentation for custom commands or delegates to man(1). */
int cmd_man(int argc, char *const *argv);

#endif
