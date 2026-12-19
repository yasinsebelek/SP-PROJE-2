/*
 * file_ops.c - Built-ins for link, symlink, readlink, chmod, umask, and unlink.
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "file_ops.h"

/* Strictly parses an octal permission/mask string (digits 0..7 up to max_val). */
static int parse_octal_mode(const char *str, mode_t max_val, mode_t *out_mode)
{
    unsigned long val = 0;

    if (str == NULL || str[0] == '\0') {
        return -1;
    }

    for (size_t i = 0; str[i] != '\0'; i++) {
        if (str[i] < '0' || str[i] > '7') {
            return -1;
        }
        val = (val << 3) | (unsigned long)(str[i] - '0');
        if (val > (unsigned long)max_val) {
            return -1;
        }
    }

    *out_mode = (mode_t)val;
    return 0;
}

/* Creates a hard link using link(). */
int cmd_mylink(int argc, char *const *argv)
{
    if (argc != 3) {
        fprintf(stderr, "Usage: mylink source target\n");
        return 1;
    }

    if (link(argv[1], argv[2]) == -1) {
        fprintf(stderr, "minishell: mylink: %s -> %s: %s\n",
                argv[1], argv[2], strerror(errno));
        return 1;
    }

    return 0;
}

/* Creates a symbolic link using symlink(). */
int cmd_mysymlink(int argc, char *const *argv)
{
    if (argc != 3) {
        fprintf(stderr, "Usage: mysymlink target link_name\n");
        return 1;
    }

    if (symlink(argv[1], argv[2]) == -1) {
        fprintf(stderr, "minishell: mysymlink: %s -> %s: %s\n",
                argv[1], argv[2], strerror(errno));
        return 1;
    }

    return 0;
}

/* Reads a symbolic link target with readlink(), growing buffer dynamically and NUL-terminating. */
int cmd_myreadlink(int argc, char *const *argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: myreadlink link_name\n");
        return 1;
    }

    size_t capacity = 256;
    char *buf = malloc(capacity);
    if (buf == NULL) {
        perror("minishell: malloc");
        return 1;
    }

    while (1) {
        ssize_t n = readlink(argv[1], buf, capacity);
        if (n == -1) {
            fprintf(stderr, "minishell: myreadlink: %s: %s\n",
                    argv[1], strerror(errno));
            free(buf);
            return 1;
        }

        if ((size_t)n < capacity) {
            buf[n] = '\0';
            printf("%s\n", buf);
            free(buf);
            return 0;
        }

        size_t new_cap = capacity * 2;
        char *grown = realloc(buf, new_cap);
        if (grown == NULL) {
            perror("minishell: realloc");
            free(buf);
            return 1;
        }
        buf = grown;
        capacity = new_cap;
    }
}

/* Changes permission bits of a file using chmod(). */
int cmd_mychmod(int argc, char *const *argv)
{
    if (argc != 3) {
        fprintf(stderr, "Usage: mychmod octal_mode file\n");
        return 1;
    }

    mode_t mode = 0;
    if (parse_octal_mode(argv[1], 07777, &mode) == -1) {
        fprintf(stderr, "minishell: mychmod: invalid octal mode '%s'\n", argv[1]);
        return 1;
    }

    if (chmod(argv[2], mode) == -1) {
        fprintf(stderr, "minishell: mychmod: %s: %s\n", argv[2], strerror(errno));
        return 1;
    }

    return 0;
}

/* Displays or sets the parent shell umask and prints effective creation permissions. */
int cmd_myumask(int argc, char *const *argv)
{
    if (argc > 2) {
        fprintf(stderr, "Usage: myumask [octal_mask]\n");
        return 1;
    }

    if (argc == 1) {
        mode_t current = umask(0);
        umask(current);
        printf("Current umask: %04o (effective file mode: %04o, dir mode: %04o)\n",
               (unsigned int)current,
               (unsigned int)(0666 & ~current),
               (unsigned int)(0777 & ~current));
        return 0;
    }

    mode_t new_mask = 0;
    if (parse_octal_mode(argv[1], 0777, &new_mask) == -1) {
        fprintf(stderr, "minishell: myumask: invalid octal mask '%s'\n", argv[1]);
        return 1;
    }

    mode_t old_mask = umask(new_mask);
    printf("umask changed: %04o -> %04o (effective file mode: %04o, dir mode: %04o)\n",
           (unsigned int)old_mask,
           (unsigned int)new_mask,
           (unsigned int)(0666 & ~new_mask),
           (unsigned int)(0777 & ~new_mask));
    return 0;
}

/* Removes a directory entry using unlink(). */
int cmd_myunlink(int argc, char *const *argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: myunlink file\n");
        return 1;
    }

    if (unlink(argv[1]) == -1) {
        fprintf(stderr, "minishell: myunlink: %s: %s\n", argv[1], strerror(errno));
        return 1;
    }

    return 0;
}
