#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>
#include "history.h"

#define INITIAL_EDIT_CAPACITY 1024

/* ============================================================================
 * Session Command History Storage
 * ============================================================================ */

static char **g_history = NULL;
static size_t g_history_count = 0;
static size_t g_history_capacity = 0;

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

static int is_blank_line(const char *line)
{
    for (size_t i = 0; line[i] != '\0'; i++) {
        if (!isspace((unsigned char)line[i])) {
            return 0;
        }
    }
    return 1;
}

void history_add(const char *line)
{
    if (line == NULL || is_blank_line(line)) {
        return;
    }

    /* Avoid storing identical consecutive entries. */
    if (g_history_count > 0 && strcmp(g_history[g_history_count - 1], line) == 0) {
        return;
    }

    if (g_history_count == g_history_capacity) {
        size_t new_cap = (g_history_capacity == 0) ? 64 : g_history_capacity * 2;
        char **grown = realloc(g_history, new_cap * sizeof(char *));
        if (grown == NULL) {
            perror("minishell: realloc");
            return;
        }
        g_history = grown;
        g_history_capacity = new_cap;
    }

    char *copy = dup_string(line);
    if (copy == NULL) {
        return;
    }

    g_history[g_history_count++] = copy;
}

void history_free(void)
{
    for (size_t i = 0; i < g_history_count; i++) {
        free(g_history[i]);
    }
    free(g_history);
    g_history = NULL;
    g_history_count = 0;
    g_history_capacity = 0;
}

int cmd_history(int argc, char *const *argv)
{
    if (argc == 2 && strcmp(argv[1], "-c") == 0) {
        history_free();
        return 0;
    }

    if (argc != 1) {
        fprintf(stderr, "Usage: history [-c]\n");
        return 1;
    }

    for (size_t i = 0; i < g_history_count; i++) {
        printf("%4zu  %s\n", i + 1, g_history[i]);
    }
    return 0;
}

/* ============================================================================
 * Interactive POSIX termios Line Editor (Up/Down History, Left/Right, Backspace)
 * ============================================================================ */

static struct termios g_orig_termios;
static int g_raw_mode_active = 0;
static int g_atexit_registered = 0;

static void restore_terminal_mode(void)
{
    if (g_raw_mode_active) {
        tcsetattr(STDIN_FILENO, TCSADRAIN, &g_orig_termios);
        g_raw_mode_active = 0;
    }
}

static int enable_raw_mode(void)
{
    if (tcgetattr(STDIN_FILENO, &g_orig_termios) == -1) {
        return -1;
    }

    if (!g_atexit_registered) {
        atexit(restore_terminal_mode);
        g_atexit_registered = 1;
    }

    struct termios raw = g_orig_termios;
    /* Disable canonical line buffering, echo, and ISIG while editing so arrow keys and Ctrl+C work cleanly. */
    raw.c_lflag &= (tcflag_t)~(ICANON | ECHO | ISIG);
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSADRAIN, &raw) == -1) {
        return -1;
    }

    g_raw_mode_active = 1;
    return 0;
}

static int ensure_edit_capacity(char **buf, size_t *cap, size_t needed)
{
    if (needed <= *cap) {
        return 0;
    }

    size_t new_cap = *cap;
    while (new_cap < needed) {
        new_cap *= 2;
    }

    char *grown = realloc(*buf, new_cap);
    if (grown == NULL) {
        perror("minishell: realloc");
        return -1;
    }

    *buf = grown;
    *cap = new_cap;
    return 0;
}

static void redraw_line(const char *prompt, const char *buf, size_t len, size_t cursor)
{
    /* Return to column 0, clear entire line, print prompt + buffer, reposition cursor. */
    printf("\r\033[2K%s%s", prompt, buf);
    if (cursor < len) {
        printf("\033[%zuD", len - cursor);
    }
    fflush(stdout);
}

static int replace_buffer(char **buf, size_t *cap, size_t *len, size_t *cursor, const char *src)
{
    size_t src_len = strlen(src);
    if (ensure_edit_capacity(buf, cap, src_len + 1) == -1) {
        return -1;
    }
    memcpy(*buf, src, src_len + 1);
    *len = src_len;
    *cursor = src_len;
    return 0;
}

int read_interactive_line(const char *prompt, char **out_line)
{
    *out_line = NULL;

    size_t cap = INITIAL_EDIT_CAPACITY;
    size_t len = 0;
    size_t cursor = 0;
    char *buf = malloc(cap);
    if (buf == NULL) {
        perror("minishell: malloc");
        return -1;
    }
    buf[0] = '\0';

    if (enable_raw_mode() == -1) {
        free(buf);
        return -1;
    }

    /* hist_index == g_history_count means editing the new (unsaved) draft line. */
    size_t hist_index = g_history_count;
    char *saved_draft = NULL;

    printf("%s", prompt);
    fflush(stdout);

    int result = 1;

    while (1) {
        unsigned char c;
        ssize_t n = read(STDIN_FILENO, &c, 1);
        if (n <= 0) {
            if (n == -1 && errno == EINTR) {
                continue;
            }
            if (len == 0) {
                result = 0;
            }
            break;
        }

        if (c == '\r' || c == '\n') {
            printf("\n");
            fflush(stdout);
            break;
        }

        if (c == 4) { /* Ctrl+D */
            if (len == 0) {
                printf("\n");
                fflush(stdout);
                result = 0;
                break;
            }
            continue;
        }

        if (c == 3) { /* Ctrl+C: cancel current line cleanly and return empty line */
            printf("^C\n");
            fflush(stdout);
            buf[0] = '\0';
            len = 0;
            cursor = 0;
            break;
        }

        if (c == 127 || c == '\b') { /* Backspace */
            if (cursor > 0) {
                memmove(buf + cursor - 1, buf + cursor, len - cursor + 1);
                cursor--;
                len--;
                redraw_line(prompt, buf, len, cursor);
            }
            continue;
        }

        if (c == 27) { /* Escape sequence (Arrow keys: ESC [ A/B/C/D) */
            unsigned char seq[2];
            if (read(STDIN_FILENO, &seq[0], 1) != 1 || read(STDIN_FILENO, &seq[1], 1) != 1) {
                continue;
            }

            if (seq[0] == '[') {
                if (seq[1] == 'A') { /* Up Arrow: older history entry */
                    if (g_history_count > 0 && hist_index > 0) {
                        if (hist_index == g_history_count) {
                            free(saved_draft);
                            saved_draft = dup_string(buf);
                        }
                        hist_index--;
                        if (replace_buffer(&buf, &cap, &len, &cursor, g_history[hist_index]) == -1) {
                            result = -1;
                            break;
                        }
                        redraw_line(prompt, buf, len, cursor);
                    }
                } else if (seq[1] == 'B') { /* Down Arrow: newer history entry or draft */
                    if (hist_index < g_history_count) {
                        hist_index++;
                        const char *target = (hist_index == g_history_count)
                                                 ? (saved_draft != NULL ? saved_draft : "")
                                                 : g_history[hist_index];
                        if (replace_buffer(&buf, &cap, &len, &cursor, target) == -1) {
                            result = -1;
                            break;
                        }
                        redraw_line(prompt, buf, len, cursor);
                    }
                } else if (seq[1] == 'C') { /* Right Arrow */
                    if (cursor < len) {
                        cursor++;
                        printf("\033[C");
                        fflush(stdout);
                    }
                } else if (seq[1] == 'D') { /* Left Arrow */
                    if (cursor > 0) {
                        cursor--;
                        printf("\033[D");
                        fflush(stdout);
                    }
                } else if (seq[1] == '3') { /* Delete key: ESC [ 3 ~ */
                    unsigned char tilde;
                    if (read(STDIN_FILENO, &tilde, 1) == 1 && tilde == '~' && cursor < len) {
                        memmove(buf + cursor, buf + cursor + 1, len - cursor);
                        len--;
                        redraw_line(prompt, buf, len, cursor);
                    }
                }
            }
            continue;
        }

        if (isprint(c)) {
            if (ensure_edit_capacity(&buf, &cap, len + 2) == -1) {
                result = -1;
                break;
            }
            memmove(buf + cursor + 1, buf + cursor, len - cursor + 1);
            buf[cursor] = (char)c;
            len++;
            cursor++;
            redraw_line(prompt, buf, len, cursor);
        }
    }

    restore_terminal_mode();
    free(saved_draft);

    if (result == 1) {
        *out_line = buf;
    } else {
        free(buf);
    }

    return result;
}
