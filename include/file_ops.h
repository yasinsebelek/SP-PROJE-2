/*
 * file_ops.h - POSIX file, link, permission, and mask built-in declarations.
 */
#ifndef FILE_OPS_H
#define FILE_OPS_H

/* Creates a hard link via link(). */
int cmd_mylink(int argc, char *const *argv);

/* Creates a symbolic link via symlink(). */
int cmd_mysymlink(int argc, char *const *argv);

/* Reads and prints a symbolic link target via readlink(). */
int cmd_myreadlink(int argc, char *const *argv);

/* Changes file permission bits using an octal mode via chmod(). */
int cmd_mychmod(int argc, char *const *argv);

/* Displays or updates the parent shell creation mask via umask(). */
int cmd_myumask(int argc, char *const *argv);

/* Removes a directory entry via unlink(). */
int cmd_myunlink(int argc, char *const *argv);

#endif
