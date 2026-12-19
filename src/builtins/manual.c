/*
 * manual.c - Built-in Unix-style manual pages for custom commands, with man(1) fallback.
 */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "manual.h"

typedef struct {
    const char *name;
    const char *summary;
    const char *synopsis;
    const char *description;
    const char *options;
    const char *syscalls;
    const char *examples;
} ManualEntry;

static const ManualEntry MANUAL_PAGES[] = {
    {
        "minishell",
        "custom POSIX mini-shell and file system analysis tool",
        "minishell",
        "Interactive POSIX mini-shell supporting external command execution,\n"
        "left-to-right I/O redirections (<, >, >>, 2>, 2>&1, N>), command history\n"
        "with Up/Down arrow navigation, directory/inode analysis, file/link\n"
        "operations, and a four-method I/O buffering benchmark.",
        "Run 'man <command>' for detailed documentation on any built-in or system command.",
        "fork(2), execvp(3), waitpid(2), open(2), dup2(2), close(2), termios(3)",
        "  ls -la > out.txt 2>&1\n"
        "  myls -F .\n"
        "  mydu -n testdir\n"
        "  man mydu"
    },
    {
        "cd",
        "change the shell working directory",
        "cd [directory]",
        "Changes the current working directory of the parent shell process.\n"
        "When invoked without arguments, changes to the directory specified by $HOME.",
        "  directory   Target directory path (defaults to $HOME).",
        "chdir(2), getenv(3)",
        "  cd src/builtins\n"
        "  cd ..\n"
        "  cd"
    },
    {
        "exit",
        "terminate the mini-shell cleanly",
        "exit",
        "Signals the main shell loop to exit cleanly after releasing all allocated\n"
        "memory, command history, and restoring any redirected file descriptors.",
        "  (no options)",
        "None (clean return from shell_run)",
        "  exit"
    },
    {
        "history",
        "display or clear the command history list",
        "history [-c]",
        "Displays previously entered commands stored in the shell session with\n"
        "1-based line numbers. In interactive terminal mode, the Up and Down arrow\n"
        "keys navigate through this history list.",
        "  -c          Clear all entries from the current session history.",
        "In-memory dynamic array (malloc/realloc/free)",
        "  history\n"
        "  history > commands.txt\n"
        "  history -c"
    },
    {
        "man",
        "display manual pages for minishell built-ins or system commands",
        "man [command]",
        "Displays built-in Unix-style manual pages for custom minishell commands.\n"
        "For any external/system command (such as 'man ls' or 'man 2 dup2'),\n"
        "transparently delegates execution to the system man(1) utility.",
        "  (no args)   List all built-in commands with available manual pages.",
        "execvp(3) (for system manual delegation)",
        "  man\n"
        "  man myls\n"
        "  man mycat_bench\n"
        "  man ls"
    },
    {
        "myls",
        "list directory contents with file-type indicators",
        "myls [-F] [-a] [directory]",
        "Lists entries in the specified directory (default '.') in alphabetical\n"
        "order using qsort(). Uses lstat() so symbolic links are classified as\n"
        "links rather than following their targets.",
        "  -F          Append type indicator: '/' directory, '@' symlink, '*' executable.\n"
        "  -a          Include hidden entries starting with '.'.",
        "opendir(3), readdir(3), lstat(2), closedir(3)",
        "  myls -F\n"
        "  myls -F src\n"
        "  myls -Fa /tmp > listing.txt"
    },
    {
        "mydu",
        "compute recursive total logical file size with inode tracking",
        "mydu [-n] [directory]",
        "Recursively traverses a directory tree and computes the total logical size\n"
        "(st_size, not physical disk blocks) of regular files in bytes and KiB/MiB.\n"
        "Skips '.' and '..', never follows symbolic links, tracks visited directories\n"
        "by (st_dev, st_ino), and keeps at most one open DIR* stream at any depth.",
        "  -n          Disable hard-link deduplication (for Experiment E3 / RQ3).",
        "opendir(3), readdir(3), closedir(3), lstat(2)",
        "  mydu .\n"
        "  mydu test_tree\n"
        "  mydu -n test_tree"
    },
    {
        "mylink",
        "create a hard link to an existing file",
        "mylink source target",
        "Creates a new directory entry 'target' referencing the same inode\n"
        "(st_dev, st_ino) as 'source', incrementing st_nlink.",
        "  source      Existing source file.\n"
        "  target      New hard-link path on the same file system.",
        "link(2)",
        "  mylink orig.txt hard.txt"
    },
    {
        "mysymlink",
        "create a symbolic link",
        "mysymlink target link_name",
        "Creates a symbolic link named 'link_name' containing the path string 'target'.",
        "  target      Target path stored inside the symbolic link.\n"
        "  link_name   Path of the new symbolic link.",
        "symlink(2)",
        "  mysymlink orig.txt sym.txt"
    },
    {
        "myreadlink",
        "display the target path of a symbolic link",
        "myreadlink link_name",
        "Reads the contents of the symbolic link 'link_name' using a dynamically\n"
        "sized buffer, appends a NUL terminator, and prints the target path.",
        "  link_name   Symbolic link to inspect.",
        "readlink(2)",
        "  myreadlink sym.txt"
    },
    {
        "mychmod",
        "change file permission bits using an octal mode",
        "mychmod octal_mode file",
        "Updates the permission bits of 'file' to the specified octal mode\n"
        "(validated strictly as octal digits 0..7 up to 07777).",
        "  octal_mode  Octal permission value (e.g., 0644, 0755, 600).\n"
        "  file        Target file or directory path.",
        "chmod(2)",
        "  mychmod 0755 script.sh\n"
        "  mychmod 0600 secret.txt"
    },
    {
        "myumask",
        "display or modify the shell file mode creation mask",
        "myumask [octal_mask]",
        "Executes in the parent shell process so the new mask persists for\n"
        "subsequent commands. Prints old/new masks and resulting effective file\n"
        "(0666 & ~mask) and directory (0777 & ~mask) creation permissions.",
        "  octal_mask  Optional octal mask (0000..0777). Omit to display current mask.",
        "umask(2)",
        "  myumask\n"
        "  myumask 0027\n"
        "  myumask 0077"
    },
    {
        "myunlink",
        "remove a file name from the directory",
        "myunlink file",
        "Removes the directory entry 'file' and decrements the inode's link count.\n"
        "If open file descriptors remain, data stays accessible until final close().",
        "  file        Path of the directory entry to remove.",
        "unlink(2)",
        "  myunlink temp.txt"
    },
    {
        "mycat_bench",
        "compare four POSIX/stdio file copying methods and verify correctness",
        "mycat_bench <source> <target_prefix>\n"
        "       mycat_bench -m <sys_byte|sys_buf|stdio_char|stdio_buf> [-b <bytes>] [-v] <source> <target>",
        "Copies 'source' to recreated separate target files using four I/O methods:\n"
        "  A (sys_byte)   : 1-byte read()/write() system calls\n"
        "  B (sys_buf)    : buffered read()/write() (128 B, 1 KiB, 8 KiB, 64 KiB)\n"
        "  C (stdio_char) : fgetc()/fputc() using int for EOF safety\n"
        "  D (stdio_buf)  : buffered fread()/fwrite() (same buffer sizes)\n"
        "Prevents copying a file onto itself and checks write/flush errors explicitly.",
        "  -m <method> Run a single method (ideal for external /usr/bin/time).\n"
        "  -b <bytes>  Buffer size in bytes for sys_buf / stdio_buf (default 8192).\n"
        "  -v          Verify byte-for-byte identity after single-method copy.",
        "open(2), read(2), write(2), close(2), unlink(2), stat(2), fopen(3), fgetc(3), fputc(3), fread(3), fwrite(3), fflush(3), fclose(3)",
        "  mycat_bench data20m.bin out_copy\n"
        "  mycat_bench -m sys_buf -b 8192 data20m.bin out_8k.bin\n"
        "  mycat_bench -m stdio_buf -b 65536 -v data20m.bin out_64k.bin"
    }
};

static const size_t MANUAL_COUNT = sizeof(MANUAL_PAGES) / sizeof(MANUAL_PAGES[0]);

static void print_manual_index(void)
{
    printf("MINISHELL BUILT-IN MANUAL PAGES\n");
    printf("================================\n");
    for (size_t i = 0; i < MANUAL_COUNT; i++) {
        printf("  %-13s - %s\n", MANUAL_PAGES[i].name, MANUAL_PAGES[i].summary);
    }
    printf("\nUsage: man <command>  (also supports system commands like 'man ls')\n");
}

static void print_manual_page(const ManualEntry *m)
{
    printf("MINISHELL(1)              Custom Mini-Shell Manual              MINISHELL(1)\n\n");
    printf("NAME\n");
    printf("       %s - %s\n\n", m->name, m->summary);
    printf("SYNOPSIS\n");
    printf("       %s\n\n", m->synopsis);
    printf("DESCRIPTION\n");
    printf("%s\n\n", m->description);
    printf("OPTIONS / ARGUMENTS\n");
    printf("%s\n\n", m->options);
    printf("SYSTEM CALLS / APIS\n");
    printf("       %s\n\n", m->syscalls);
    printf("EXAMPLES\n");
    printf("%s\n", m->examples);
}

/* Prints built-in manual index or page; delegates unknown topics to system man(1). */
int cmd_man(int argc, char *const *argv)
{
    if (argc == 1) {
        print_manual_index();
        return 0;
    }

    if (argc == 2) {
        for (size_t i = 0; i < MANUAL_COUNT; i++) {
            if (strcmp(argv[1], MANUAL_PAGES[i].name) == 0) {
                print_manual_page(&MANUAL_PAGES[i]);
                return 0;
            }
        }
    }

    execvp("man", argv);
    if (errno == ENOENT) {
        fprintf(stderr, "minishell: man: system 'man' command not found\n");
    } else {
        fprintf(stderr, "minishell: man: %s\n", strerror(errno));
    }
    return 127;
}
