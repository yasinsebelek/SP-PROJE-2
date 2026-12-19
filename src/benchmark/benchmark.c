#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "benchmark.h"

/* ============================================================================
 * Helpers: Same-file Protection, Safe Recreation, and Byte-by-Byte Verification
 * ============================================================================ */

static int ensure_separate_files(const char *src, const char *dst)
{
    struct stat st_src;
    struct stat st_dst;

    if (stat(src, &st_src) == -1) {
        fprintf(stderr, "minishell: mycat_bench: %s: %s\n", src, strerror(errno));
        return -1;
    }

    if (!S_ISREG(st_src.st_mode)) {
        fprintf(stderr, "minishell: mycat_bench: %s: source must be a regular file\n", src);
        return -1;
    }

    if (stat(dst, &st_dst) == 0) {
        if (st_src.st_dev == st_dst.st_dev && st_src.st_ino == st_dst.st_ino) {
            fprintf(stderr, "minishell: mycat_bench: source and target must be different files\n");
            return -1;
        }
    }

    return 0;
}

/* Removes any leftover target file from previous runs before recreating it. */
static int remove_leftover_target(const char *dst)
{
    if (unlink(dst) == -1 && errno != ENOENT) {
        fprintf(stderr, "minishell: mycat_bench: unlink %s: %s\n", dst, strerror(errno));
        return -1;
    }
    return 0;
}

static int write_all_fd(int fd, const unsigned char *buf, size_t len, const char *dst)
{
    size_t written = 0;

    while (written < len) {
        ssize_t n = write(fd, buf + written, len - written);
        if (n == -1) {
            fprintf(stderr, "minishell: mycat_bench: write %s: %s\n", dst, strerror(errno));
            return -1;
        }
        if (n == 0) {
            fprintf(stderr, "minishell: mycat_bench: write %s: zero bytes written\n", dst);
            return -1;
        }
        written += (size_t)n;
    }

    return 0;
}

/* ============================================================================
 * Method A: Byte-level system calls — read(fd, &c, 1) and write(fd, &c, 1)
 * ============================================================================ */

static int copy_sys_byte(const char *src, const char *dst)
{
    if (ensure_separate_files(src, dst) == -1 || remove_leftover_target(dst) == -1) {
        return -1;
    }

    int in_fd = open(src, O_RDONLY);
    if (in_fd == -1) {
        fprintf(stderr, "minishell: mycat_bench: open %s: %s\n", src, strerror(errno));
        return -1;
    }

    int out_fd = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out_fd == -1) {
        fprintf(stderr, "minishell: mycat_bench: open %s: %s\n", dst, strerror(errno));
        close(in_fd);
        return -1;
    }

    unsigned char c;
    int status = 0;

    while (1) {
        ssize_t n = read(in_fd, &c, 1);
        if (n == -1) {
            fprintf(stderr, "minishell: mycat_bench: read %s: %s\n", src, strerror(errno));
            status = -1;
            break;
        }
        if (n == 0) {
            break;
        }
        if (write_all_fd(out_fd, &c, 1, dst) == -1) {
            status = -1;
            break;
        }
    }

    if (close(out_fd) == -1) {
        fprintf(stderr, "minishell: mycat_bench: close %s: %s\n", dst, strerror(errno));
        status = -1;
    }
    if (close(in_fd) == -1) {
        fprintf(stderr, "minishell: mycat_bench: close %s: %s\n", src, strerror(errno));
        status = -1;
    }

    return status;
}

/* ============================================================================
 * Method B: Buffered system calls — read()/write() with buf_size
 * ============================================================================ */

static int copy_sys_buf(const char *src, const char *dst, size_t buf_size)
{
    if (ensure_separate_files(src, dst) == -1 || remove_leftover_target(dst) == -1) {
        return -1;
    }

    unsigned char *buf = malloc(buf_size);
    if (buf == NULL) {
        perror("minishell: malloc");
        return -1;
    }

    int in_fd = open(src, O_RDONLY);
    if (in_fd == -1) {
        fprintf(stderr, "minishell: mycat_bench: open %s: %s\n", src, strerror(errno));
        free(buf);
        return -1;
    }

    int out_fd = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out_fd == -1) {
        fprintf(stderr, "minishell: mycat_bench: open %s: %s\n", dst, strerror(errno));
        close(in_fd);
        free(buf);
        return -1;
    }

    int status = 0;

    while (1) {
        ssize_t n = read(in_fd, buf, buf_size);
        if (n == -1) {
            fprintf(stderr, "minishell: mycat_bench: read %s: %s\n", src, strerror(errno));
            status = -1;
            break;
        }
        if (n == 0) {
            break;
        }
        if (write_all_fd(out_fd, buf, (size_t)n, dst) == -1) {
            status = -1;
            break;
        }
    }

    free(buf);

    if (close(out_fd) == -1) {
        fprintf(stderr, "minishell: mycat_bench: close %s: %s\n", dst, strerror(errno));
        status = -1;
    }
    if (close(in_fd) == -1) {
        fprintf(stderr, "minishell: mycat_bench: close %s: %s\n", src, strerror(errno));
        status = -1;
    }

    return status;
}

/* ============================================================================
 * Method C: Character-level stdio — fgetc()/fputc() (read value stored in int)
 * ============================================================================ */

static int copy_stdio_char(const char *src, const char *dst)
{
    if (ensure_separate_files(src, dst) == -1 || remove_leftover_target(dst) == -1) {
        return -1;
    }

    FILE *in = fopen(src, "rb");
    if (in == NULL) {
        fprintf(stderr, "minishell: mycat_bench: fopen %s: %s\n", src, strerror(errno));
        return -1;
    }

    FILE *out = fopen(dst, "wb");
    if (out == NULL) {
        fprintf(stderr, "minishell: mycat_bench: fopen %s: %s\n", dst, strerror(errno));
        fclose(in);
        return -1;
    }

    int status = 0;
    int ch; /* Must be int so EOF (-1) is distinguished from byte 0xFF. */

    while ((ch = fgetc(in)) != EOF) {
        if (fputc(ch, out) == EOF) {
            fprintf(stderr, "minishell: mycat_bench: fputc %s: %s\n", dst, strerror(errno));
            status = -1;
            break;
        }
    }

    if (status == 0 && ferror(in)) {
        fprintf(stderr, "minishell: mycat_bench: fgetc %s: read error\n", src);
        status = -1;
    }

    /* Flush and check stdio write errors explicitly before fclose(). */
    if (fflush(out) != 0 || ferror(out)) {
        fprintf(stderr, "minishell: mycat_bench: fflush/write %s: %s\n", dst, strerror(errno));
        status = -1;
    }

    if (fclose(out) != 0) {
        fprintf(stderr, "minishell: mycat_bench: fclose %s: %s\n", dst, strerror(errno));
        status = -1;
    }
    if (fclose(in) != 0) {
        fprintf(stderr, "minishell: mycat_bench: fclose %s: %s\n", src, strerror(errno));
        status = -1;
    }

    return status;
}

/* ============================================================================
 * Method D: Buffered stdio — fread()/fwrite() with buf_size
 * ============================================================================ */

static int copy_stdio_buf(const char *src, const char *dst, size_t buf_size)
{
    if (ensure_separate_files(src, dst) == -1 || remove_leftover_target(dst) == -1) {
        return -1;
    }

    unsigned char *buf = malloc(buf_size);
    if (buf == NULL) {
        perror("minishell: malloc");
        return -1;
    }

    FILE *in = fopen(src, "rb");
    if (in == NULL) {
        fprintf(stderr, "minishell: mycat_bench: fopen %s: %s\n", src, strerror(errno));
        free(buf);
        return -1;
    }

    FILE *out = fopen(dst, "wb");
    if (out == NULL) {
        fprintf(stderr, "minishell: mycat_bench: fopen %s: %s\n", dst, strerror(errno));
        fclose(in);
        free(buf);
        return -1;
    }

    int status = 0;

    while (1) {
        size_t n = fread(buf, 1, buf_size, in);
        if (n > 0) {
            if (fwrite(buf, 1, n, out) != n) {
                fprintf(stderr, "minishell: mycat_bench: fwrite %s: %s\n", dst, strerror(errno));
                status = -1;
                break;
            }
        }
        if (n < buf_size) {
            if (ferror(in)) {
                fprintf(stderr, "minishell: mycat_bench: fread %s: read error\n", src);
                status = -1;
            }
            break;
        }
    }

    free(buf);

    /* Flush and check stdio write errors explicitly before fclose(). */
    if (fflush(out) != 0 || ferror(out)) {
        fprintf(stderr, "minishell: mycat_bench: fflush/write %s: %s\n", dst, strerror(errno));
        status = -1;
    }

    if (fclose(out) != 0) {
        fprintf(stderr, "minishell: mycat_bench: fclose %s: %s\n", dst, strerror(errno));
        status = -1;
    }
    if (fclose(in) != 0) {
        fprintf(stderr, "minishell: mycat_bench: fclose %s: %s\n", src, strerror(errno));
        status = -1;
    }

    return status;
}

/* ============================================================================
 * Byte-for-Byte Output Verification
 * ============================================================================ */

static int verify_files_identical(const char *src, const char *dst)
{
    struct stat st_src;
    struct stat st_dst;

    if (stat(src, &st_src) == -1 || stat(dst, &st_dst) == -1) {
        fprintf(stderr, "minishell: mycat_bench: stat verification failed: %s\n", strerror(errno));
        return -1;
    }

    if (st_src.st_size != st_dst.st_size) {
        fprintf(stderr, "minishell: mycat_bench: size mismatch (%s: %llu vs %s: %llu)\n",
                src, (unsigned long long)st_src.st_size,
                dst, (unsigned long long)st_dst.st_size);
        return -1;
    }

    FILE *fa = fopen(src, "rb");
    FILE *fb = fopen(dst, "rb");
    if (fa == NULL || fb == NULL) {
        fprintf(stderr, "minishell: mycat_bench: verification fopen failed: %s\n", strerror(errno));
        if (fa != NULL) {
            fclose(fa);
        }
        if (fb != NULL) {
            fclose(fb);
        }
        return -1;
    }

    unsigned char buf_a[65536];
    unsigned char buf_b[65536];
    int match = 0;

    while (1) {
        size_t na = fread(buf_a, 1, sizeof(buf_a), fa);
        size_t nb = fread(buf_b, 1, sizeof(buf_b), fb);

        if (na != nb || memcmp(buf_a, buf_b, na) != 0) {
            fprintf(stderr, "minishell: mycat_bench: content mismatch between %s and %s\n", src, dst);
            match = -1;
            break;
        }
        if (na == 0) {
            if (ferror(fa) || ferror(fb)) {
                fprintf(stderr, "minishell: mycat_bench: read error during verification\n");
                match = -1;
            }
            break;
        }
    }

    fclose(fa);
    fclose(fb);
    return match;
}

/* ============================================================================
 * CLI Dispatch:
 *   1) mycat_bench source target_prefix
 *      Runs all 4 methods (10 configurations) to separate targets and verifies each.
 *   2) mycat_bench -m <sys_byte|sys_buf|stdio_char|stdio_buf> [-b <bytes>] [-v] source target
 *      Runs a single method (ideal for external timing with `time` / `/usr/bin/time`).
 * ============================================================================ */

static int parse_buf_size(const char *str, size_t *out_size)
{
    char *end = NULL;
    errno = 0;
    unsigned long val = strtoul(str, &end, 10);

    if (str[0] == '\0' || str[0] == '-' || errno != 0 || *end != '\0' || val == 0) {
        return -1;
    }

    *out_size = (size_t)val;
    return 0;
}

static void print_usage(void)
{
    fprintf(stderr, "Usage:\n");
    fprintf(stderr, "  mycat_bench <source> <target_prefix>\n");
    fprintf(stderr, "  mycat_bench -m <sys_byte|sys_buf|stdio_char|stdio_buf> [-b <bytes>] [-v] <source> <target>\n");
}

static int run_single_method(const char *method, size_t buf_size, int verify,
                             const char *src, const char *dst)
{
    int rc;

    if (strcmp(method, "sys_byte") == 0) {
        rc = copy_sys_byte(src, dst);
    } else if (strcmp(method, "sys_buf") == 0) {
        rc = copy_sys_buf(src, dst, buf_size);
    } else if (strcmp(method, "stdio_char") == 0) {
        rc = copy_stdio_char(src, dst);
    } else if (strcmp(method, "stdio_buf") == 0) {
        rc = copy_stdio_buf(src, dst, buf_size);
    } else {
        fprintf(stderr, "minishell: mycat_bench: unknown method '%s'\n", method);
        print_usage();
        return 1;
    }

    if (rc == -1) {
        return 1;
    }

    if (verify) {
        if (verify_files_identical(src, dst) == -1) {
            return 1;
        }
        printf("PASS: %s (%zu B) -> %s verified identical\n", method, buf_size, dst);
    }

    return 0;
}

static int run_all_methods(const char *src, const char *target_prefix)
{
    static const struct {
        const char *label;
        const char *method;
        const char *suffix;
        size_t buf_size;
    } cases[] = {
        {"A - read/write (1 B)",      "sys_byte",   "_sys_1B",      1},
        {"B - read/write (128 B)",    "sys_buf",    "_sys_128B",    128},
        {"B - read/write (1 KiB)",    "sys_buf",    "_sys_1KiB",    1024},
        {"B - read/write (8 KiB)",    "sys_buf",    "_sys_8KiB",    8192},
        {"B - read/write (64 KiB)",   "sys_buf",    "_sys_64KiB",   65536},
        {"C - fgetc/fputc (int)",     "stdio_char", "_stdio_char",  1},
        {"D - fread/fwrite (128 B)",  "stdio_buf",  "_stdio_128B",  128},
        {"D - fread/fwrite (1 KiB)",  "stdio_buf",  "_stdio_1KiB",  1024},
        {"D - fread/fwrite (8 KiB)",  "stdio_buf",  "_stdio_8KiB",  8192},
        {"D - fread/fwrite (64 KiB)", "stdio_buf",  "_stdio_64KiB", 65536}
    };

    struct stat st_src;
    if (stat(src, &st_src) == -1) {
        fprintf(stderr, "minishell: mycat_bench: %s: %s\n", src, strerror(errno));
        return 1;
    }

    printf("Source: %s (%llu bytes / %.2f MiB)\n",
           src,
           (unsigned long long)st_src.st_size,
           (double)st_src.st_size / (1024.0 * 1024.0));

    size_t num_cases = sizeof(cases) / sizeof(cases[0]);
    size_t prefix_len = strlen(target_prefix);
    int all_ok = 1;

    for (size_t i = 0; i < num_cases; i++) {
        size_t dst_len = prefix_len + strlen(cases[i].suffix) + 1;
        char *dst = malloc(dst_len);
        if (dst == NULL) {
            perror("minishell: malloc");
            return 1;
        }
        snprintf(dst, dst_len, "%s%s", target_prefix, cases[i].suffix);

        int rc = run_single_method(cases[i].method, cases[i].buf_size, 0, src, dst);
        if (rc != 0 || verify_files_identical(src, dst) == -1) {
            printf("[FAIL] %-28s -> %s\n", cases[i].label, dst);
            all_ok = 0;
        } else {
            printf("[PASS] %-28s -> %s\n", cases[i].label, dst);
        }

        free(dst);
    }

    return all_ok ? 0 : 1;
}

int cmd_mycat_bench(int argc, char *const *argv)
{
    if (argc == 3 && argv[1][0] != '-') {
        return run_all_methods(argv[1], argv[2]);
    }

    const char *method = NULL;
    size_t buf_size = 8192;
    int verify = 0;
    const char *pos[2] = {NULL, NULL};
    int pos_count = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-m") == 0) {
            if (i + 1 >= argc) {
                print_usage();
                return 1;
            }
            method = argv[++i];
        } else if (strcmp(argv[i], "-b") == 0) {
            if (i + 1 >= argc || parse_buf_size(argv[++i], &buf_size) == -1) {
                fprintf(stderr, "minishell: mycat_bench: invalid buffer size\n");
                return 1;
            }
        } else if (strcmp(argv[i], "-v") == 0) {
            verify = 1;
        } else if (argv[i][0] == '-') {
            fprintf(stderr, "minishell: mycat_bench: unknown option '%s'\n", argv[i]);
            print_usage();
            return 1;
        } else {
            if (pos_count >= 2) {
                print_usage();
                return 1;
            }
            pos[pos_count++] = argv[i];
        }
    }

    if (method == NULL || pos_count != 2) {
        print_usage();
        return 1;
    }

    return run_single_method(method, buf_size, verify, pos[0], pos[1]);
}
