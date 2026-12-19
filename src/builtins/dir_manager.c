#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include "dir_manager.h"

/* ============================================================================
 * Shared Helpers
 * ============================================================================ */

static char *dup_string(const char *src)
{
    size_t len = strlen(src);
    char *copy = malloc(len + 1);
    if (copy == NULL) {
        perror("minishell: malloc");
        return NULL;
    }
    memcpy(copy, src, len + 1);
    return copy;
}

static char *join_path(const char *dir, const char *name)
{
    size_t dir_len = strlen(dir);
    size_t name_len = strlen(name);
    int need_slash = (dir_len > 0 && dir[dir_len - 1] != '/');
    size_t total = dir_len + (size_t)need_slash + name_len + 1;

    char *path = malloc(total);
    if (path == NULL) {
        perror("minishell: malloc");
        return NULL;
    }

    memcpy(path, dir, dir_len);
    if (need_slash) {
        path[dir_len] = '/';
        memcpy(path + dir_len + 1, name, name_len + 1);
    } else {
        memcpy(path + dir_len, name, name_len + 1);
    }

    return path;
}

/* ============================================================================
 * myls -F [directory]
 * ============================================================================ */

typedef struct {
    char *name;
    char suffix;
} LsEntry;

static int compare_ls_entries(const void *a, const void *b)
{
    const LsEntry *ea = (const LsEntry *)a;
    const LsEntry *eb = (const LsEntry *)b;
    return strcmp(ea->name, eb->name);
}

static char classify_suffix(mode_t mode)
{
    if (S_ISDIR(mode)) {
        return '/';
    }
    if (S_ISLNK(mode)) {
        return '@';
    }
    if (S_ISREG(mode) && (mode & (S_IXUSR | S_IXGRP | S_IXOTH)) != 0) {
        return '*';
    }
    return '\0';
}

static void free_ls_entries(LsEntry *entries, size_t count)
{
    for (size_t i = 0; i < count; i++) {
        free(entries[i].name);
    }
    free(entries);
}

int cmd_myls(int argc, char *const *argv)
{
    int classify = 0;
    int show_all = 0;
    const char *target_dir = ".";
    int dir_specified = 0;

    for (int i = 1; i < argc; i++) {
        if (argv[i][0] == '-' && argv[i][1] != '\0') {
            for (size_t k = 1; argv[i][k] != '\0'; k++) {
                if (argv[i][k] == 'F') {
                    classify = 1;
                } else if (argv[i][k] == 'a') {
                    show_all = 1;
                } else {
                    fprintf(stderr, "minishell: myls: invalid option -- '%c'\n", argv[i][k]);
                    fprintf(stderr, "Usage: myls [-F] [-a] [directory]\n");
                    return 1;
                }
            }
        } else {
            if (dir_specified) {
                fprintf(stderr, "minishell: myls: too many directory arguments\n");
                return 1;
            }
            target_dir = argv[i];
            dir_specified = 1;
        }
    }

    DIR *dir = opendir(target_dir);
    if (dir == NULL) {
        fprintf(stderr, "minishell: myls: %s: %s\n", target_dir, strerror(errno));
        return 1;
    }

    LsEntry *entries = NULL;
    size_t count = 0;
    size_t capacity = 0;
    int had_error = 0;

    while (1) {
        errno = 0;
        struct dirent *de = readdir(dir);
        if (de == NULL) {
            if (errno != 0) {
                fprintf(stderr, "minishell: myls: readdir %s: %s\n",
                        target_dir, strerror(errno));
                had_error = 1;
            }
            break;
        }

        if (!show_all && de->d_name[0] == '.') {
            continue;
        }

        char suffix = '\0';
        if (classify) {
            char *full_path = join_path(target_dir, de->d_name);
            if (full_path == NULL) {
                had_error = 1;
                break;
            }

            struct stat st;
            /* Use lstat() so symbolic links are identified directly without following targets. */
            if (lstat(full_path, &st) == -1) {
                fprintf(stderr, "minishell: myls: lstat %s: %s\n",
                        full_path, strerror(errno));
                had_error = 1;
            } else {
                suffix = classify_suffix(st.st_mode);
            }
            free(full_path);
        }

        if (count == capacity) {
            size_t new_cap = (capacity == 0) ? 32 : capacity * 2;
            LsEntry *grown = realloc(entries, new_cap * sizeof(*entries));
            if (grown == NULL) {
                perror("minishell: realloc");
                had_error = 1;
                break;
            }
            entries = grown;
            capacity = new_cap;
        }

        /* Copy d_name because readdir()'s internal buffer is overwritten on subsequent calls. */
        entries[count].name = dup_string(de->d_name);
        if (entries[count].name == NULL) {
            had_error = 1;
            break;
        }
        entries[count].suffix = suffix;
        count++;
    }

    if (closedir(dir) == -1) {
        fprintf(stderr, "minishell: myls: closedir %s: %s\n",
                target_dir, strerror(errno));
        had_error = 1;
    }

    if (count > 1) {
        qsort(entries, count, sizeof(*entries), compare_ls_entries);
    }

    for (size_t i = 0; i < count; i++) {
        if (entries[i].suffix != '\0') {
            printf("%s%c\n", entries[i].name, entries[i].suffix);
        } else {
            printf("%s\n", entries[i].name);
        }
    }

    free_ls_entries(entries, count);
    return had_error ? 1 : 0;
}

/* ============================================================================
 * Inode Hash Set for (st_dev, st_ino) Tracking
 * ============================================================================ */

typedef struct {
    dev_t dev;
    ino_t ino;
    int occupied;
} InodeSlot;

typedef struct {
    InodeSlot *slots;
    size_t capacity;
    size_t count;
} InodeSet;

static size_t hash_dev_ino(dev_t dev, ino_t ino)
{
    unsigned long long x = ((unsigned long long)dev * 11400714819323198485ULL) ^
                           ((unsigned long long)ino * 14029467366897019727ULL);
    x ^= (x >> 33);
    x *= 0xff51afd7ed558ccdULL;
    x ^= (x >> 33);
    return (size_t)x;
}

static int inode_set_init(InodeSet *set, size_t initial_cap)
{
    set->slots = calloc(initial_cap, sizeof(InodeSlot));
    if (set->slots == NULL) {
        perror("minishell: calloc");
        set->capacity = 0;
        set->count = 0;
        return -1;
    }
    set->capacity = initial_cap;
    set->count = 0;
    return 0;
}

static void inode_set_free(InodeSet *set)
{
    free(set->slots);
    set->slots = NULL;
    set->capacity = 0;
    set->count = 0;
}

static int inode_set_grow(InodeSet *set)
{
    size_t new_cap = set->capacity * 2;
    InodeSlot *new_slots = calloc(new_cap, sizeof(InodeSlot));
    if (new_slots == NULL) {
        perror("minishell: calloc");
        return -1;
    }

    for (size_t i = 0; i < set->capacity; i++) {
        if (set->slots[i].occupied) {
            size_t idx = hash_dev_ino(set->slots[i].dev, set->slots[i].ino) & (new_cap - 1);
            while (new_slots[idx].occupied) {
                idx = (idx + 1) & (new_cap - 1);
            }
            new_slots[idx] = set->slots[i];
        }
    }

    free(set->slots);
    set->slots = new_slots;
    set->capacity = new_cap;
    return 0;
}

/*
 * Inserts (dev, ino) if not already present.
 * Returns:
 *   1  : newly inserted (not seen before)
 *   0  : already present (duplicate hard link or visited directory)
 *  -1  : memory allocation error
 */
static int inode_set_insert(InodeSet *set, dev_t dev, ino_t ino)
{
    if ((set->count + 1) * 10 >= set->capacity * 7) {
        if (inode_set_grow(set) == -1) {
            return -1;
        }
    }

    size_t mask = set->capacity - 1;
    size_t idx = hash_dev_ino(dev, ino) & mask;

    while (set->slots[idx].occupied) {
        if (set->slots[idx].dev == dev && set->slots[idx].ino == ino) {
            return 0;
        }
        idx = (idx + 1) & mask;
    }

    set->slots[idx].dev = dev;
    set->slots[idx].ino = ino;
    set->slots[idx].occupied = 1;
    set->count++;
    return 1;
}

/* ============================================================================
 * Directory Stack (keeps at most 1 open DIR* stream at any depth)
 * ============================================================================ */

typedef struct {
    char **paths;
    size_t count;
    size_t capacity;
} PathStack;

static void path_stack_free(PathStack *stack)
{
    for (size_t i = 0; i < stack->count; i++) {
        free(stack->paths[i]);
    }
    free(stack->paths);
    stack->paths = NULL;
    stack->count = 0;
    stack->capacity = 0;
}

static int path_stack_push(PathStack *stack, char *path)
{
    if (stack->count == stack->capacity) {
        size_t new_cap = (stack->capacity == 0) ? 64 : stack->capacity * 2;
        char **grown = realloc(stack->paths, new_cap * sizeof(char *));
        if (grown == NULL) {
            perror("minishell: realloc");
            free(path);
            return -1;
        }
        stack->paths = grown;
        stack->capacity = new_cap;
    }

    stack->paths[stack->count++] = path;
    return 0;
}

static char *path_stack_pop(PathStack *stack)
{
    if (stack->count == 0) {
        return NULL;
    }
    return stack->paths[--stack->count];
}

/* ============================================================================
 * mydu [-n] [directory]
 * ============================================================================ */

static void print_du_summary(unsigned long long total_bytes,
                             unsigned long long file_count,
                             unsigned long long dir_count,
                             unsigned long long error_count,
                             int track_hardlinks)
{
    double kib = (double)total_bytes / 1024.0;
    double mib = (double)total_bytes / (1024.0 * 1024.0);

    if (total_bytes >= 1024ULL * 1024ULL) {
        printf("Total logical size: %llu bytes (%.2f MiB / %.2f KiB)\n",
               total_bytes, mib, kib);
    } else {
        printf("Total logical size: %llu bytes (%.2f KiB)\n",
               total_bytes, kib);
    }

    printf("Files: %llu, Directories: %llu, Errors: %llu (hard-link tracking: %s)\n",
           file_count, dir_count, error_count,
           track_hardlinks ? "enabled" : "disabled");
}

int cmd_mydu(int argc, char *const *argv)
{
    int track_hardlinks = 1;
    const char *root_path = ".";
    int path_specified = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-n") == 0) {
            track_hardlinks = 0;
        } else if (argv[i][0] == '-' && argv[i][1] != '\0') {
            fprintf(stderr, "minishell: mydu: invalid option '%s'\n", argv[i]);
            fprintf(stderr, "Usage: mydu [-n] [directory]\n");
            return 1;
        } else {
            if (path_specified) {
                fprintf(stderr, "minishell: mydu: too many path arguments\n");
                return 1;
            }
            root_path = argv[i];
            path_specified = 1;
        }
    }

    struct stat root_st;
    if (lstat(root_path, &root_st) == -1) {
        fprintf(stderr, "minishell: mydu: lstat %s: %s\n", root_path, strerror(errno));
        return 1;
    }

    if (S_ISREG(root_st.st_mode)) {
        print_du_summary((unsigned long long)root_st.st_size, 1, 0, 0, track_hardlinks);
        return 0;
    }

    if (!S_ISDIR(root_st.st_mode)) {
        /* Symbolic links and special files are not followed or counted as regular files. */
        print_du_summary(0, 0, 0, 0, track_hardlinks);
        return 0;
    }

    InodeSet visited_dirs;
    InodeSet visited_files;
    PathStack dir_stack = {NULL, 0, 0};

    if (inode_set_init(&visited_dirs, 256) == -1) {
        return 1;
    }
    if (inode_set_init(&visited_files, 1024) == -1) {
        inode_set_free(&visited_dirs);
        return 1;
    }

    if (inode_set_insert(&visited_dirs, root_st.st_dev, root_st.st_ino) == -1) {
        inode_set_free(&visited_dirs);
        inode_set_free(&visited_files);
        return 1;
    }

    char *root_copy = dup_string(root_path);
    if (root_copy == NULL || path_stack_push(&dir_stack, root_copy) == -1) {
        inode_set_free(&visited_dirs);
        inode_set_free(&visited_files);
        path_stack_free(&dir_stack);
        return 1;
    }

    unsigned long long total_bytes = 0;
    unsigned long long file_count = 0;
    unsigned long long dir_count = 0;
    unsigned long long error_count = 0;

    while (dir_stack.count > 0) {
        char *current_dir = path_stack_pop(&dir_stack);
        dir_count++;

        DIR *dir = opendir(current_dir);
        if (dir == NULL) {
            fprintf(stderr, "minishell: mydu: opendir %s: %s\n",
                    current_dir, strerror(errno));
            error_count++;
            free(current_dir);
            continue;
        }

        while (1) {
            errno = 0;
            struct dirent *de = readdir(dir);
            if (de == NULL) {
                if (errno != 0) {
                    fprintf(stderr, "minishell: mydu: readdir %s: %s\n",
                            current_dir, strerror(errno));
                    error_count++;
                }
                break;
            }

            if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0) {
                continue;
            }

            char *entry_path = join_path(current_dir, de->d_name);
            if (entry_path == NULL) {
                error_count++;
                continue;
            }

            struct stat st;
            /* Use lstat() so symbolic links are never followed into directory cycles. */
            if (lstat(entry_path, &st) == -1) {
                fprintf(stderr, "minishell: mydu: lstat %s: %s\n",
                        entry_path, strerror(errno));
                error_count++;
                free(entry_path);
                continue;
            }

            if (S_ISREG(st.st_mode)) {
                int should_count = 1;
                if (track_hardlinks) {
                    int ins = inode_set_insert(&visited_files, st.st_dev, st.st_ino);
                    if (ins == -1) {
                        error_count++;
                        free(entry_path);
                        continue;
                    }
                    should_count = ins;
                }

                if (should_count) {
                    total_bytes += (unsigned long long)st.st_size;
                    file_count++;
                }
                free(entry_path);
            } else if (S_ISDIR(st.st_mode)) {
                int ins = inode_set_insert(&visited_dirs, st.st_dev, st.st_ino);
                if (ins == 1) {
                    /* Defer descending until after closedir(dir) so open DIR* count stays <= 1. */
                    if (path_stack_push(&dir_stack, entry_path) == -1) {
                        error_count++;
                    }
                } else {
                    if (ins == -1) {
                        error_count++;
                    }
                    free(entry_path);
                }
            } else {
                free(entry_path);
            }
        }

        if (closedir(dir) == -1) {
            fprintf(stderr, "minishell: mydu: closedir %s: %s\n",
                    current_dir, strerror(errno));
            error_count++;
        }

        free(current_dir);
    }

    print_du_summary(total_bytes, file_count, dir_count, error_count, track_hardlinks);

    path_stack_free(&dir_stack);
    inode_set_free(&visited_dirs);
    inode_set_free(&visited_files);

    return error_count > 0 ? 1 : 0;
}
