/*
 * dir_manager.h - Directory listing (myls) and recursive inode-aware size analysis (mydu).
 */
#ifndef DIR_MANAGER_H
#define DIR_MANAGER_H

/* Lists directory entries sorted alphabetically; -F adds /, @, * suffixes via lstat(). */
int cmd_myls(int argc, char *const *argv);

/* Computes recursive total logical file size (st_size); -n disables hard-link tracking. */
int cmd_mydu(int argc, char *const *argv);

#endif
