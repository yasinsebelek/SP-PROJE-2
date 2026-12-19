# Custom Mini-Shell and File System Analysis Tool (`minishell`)

> **Sakarya University — Software Engineering Department**  
> **2026–2027 Fall — System Programming Term Project 2**

A modular C/POSIX mini-shell and file system analysis suite built strictly with standard C and POSIX system calls (no external libraries). It combines process management, left-to-right file descriptor redirections, interactive terminal line editing with command history, built-in Unix-style manual pages, recursive directory/inode analysis, file/link operations, and a four-method I/O buffering benchmark.

---

## Key Features

- **Interactive POSIX Mini-Shell:** Dynamic input buffering (`1024 B` initial capacity, doubling via `realloc()`), single/double quote support with multi-line continuation (`> `), interactive `termios` line editing (`↑`/`↓` command history, `←`/`→` cursor movement, Backspace/Delete, `Ctrl+C`/`Ctrl+D`), and clean error recovery.
- **Full Left-to-Right Redirection Engine:** Supports `>`, `>>`, `<`, `2>`, `2>&1`, and arbitrary `N>` (e.g., `3>`, `9>`) for external commands, child project built-ins, and parent shell built-ins (with temporary FD save/restore).
- **Directory & Inode Analysis:** `myls -F` (`lstat()` classification and alphabetical sorting) and `mydu [-n]` (`st_size` logical sizing, `(st_dev, st_ino)` hash set for hard-link deduplication and cycle protection, bounded `<= 1` open `DIR*` stream at any depth).
- **File & Link Operations:** `mylink`, `mysymlink`, `myreadlink`, `mychmod`, `myumask`, `myunlink`, plus a standalone verification program demonstrating open-FD survival after `unlink()`.
- **4-Method I/O Buffering Benchmark (`mycat_bench`):** Compares byte-level syscalls, buffered syscalls (`128 B`, `1 KiB`, `8 KiB`, `64 KiB`), character-level `stdio` (`int` return handling), and buffered `stdio`, with explicit write/flush checks and byte-for-byte verification.
- **Built-in Manual System (`man`):** Unix-style manual pages for all custom commands (`man myls`, `man mydu`, `man mycat_bench`, etc.) with transparent `execvp()` fallback to system `man(1)` for external commands (`man ls`).

---

## System Architecture

The codebase is organized into three layers: **Input & Parsing**, **Execution & Redirection**, and **Built-ins / File System / Benchmark**.

```text
                             MINISHELL
                                 |
                                 v
                      MAIN LOOP (shell.c)
                [termios history / dynamic realloc]
                                 |
                                 v
                     TOKENIZER (tokenizer.c)
           [whitespace, quotes, unquoted < > >> >&, has_redir]
                                 |
                                 v
                       PARSER (parser.c)
      [fast path if !has_redir | extract_redirections if has_redir]
                      [CommandType classification]
                                 |
                                 v
                     EXECUTOR (executor.c)
                                 |
          +----------------------+----------------------+
          |                      |                      |
          v                      v                      v
    SHELL BUILT-IN       PROJECT BUILT-IN       EXTERNAL COMMAND
   (Parent Process)       (Child Process)        (Child Process)
   cd, exit, myumask,   myls, mydu, mylink,    ls, cat, pwd, ...
        history          file_ops, bench, man           |
          |                      |                      v
          v                      v                REDIRECTION
  [Temp FD Save/Restore]   REDIRECTION             (dup2)
          |                 (dup2)                      |
          v                      |                      v
    DIRECT CALL                  v                  execvp()
                           FUNCTION CALL
                          + fflush + _exit
```

---

## Directory Structure

```text
SP-PROJE-2/
├── Makefile                        # Builds minishell with -Wall -Wextra -Wpedantic
├── README.md                       # Project documentation
├── doc/
│   └── Project_Report.pdf          # Technical report (max 10 pages)
├── include/
│   ├── shell.h                     # Main REPL entry point
│   ├── history.h                   # Session history & POSIX termios line editor
│   ├── tokenizer.h                 # Token, TokenType, lexical scanner API
│   ├── redirection.h               # Redirection, SavedFd, extract/apply/save/restore API
│   ├── parser.h                    # CommandType, Command, parse_command API
│   ├── executor.h                  # Three-way command execution API
│   ├── builtins.h                  # Built-in classification and dispatch API
│   ├── manual.h                    # Built-in man page API
│   ├── dir_manager.h               # myls and mydu declarations
│   ├── file_ops.h                  # Link, chmod, umask, unlink declarations
│   └── benchmark.h                 # mycat_bench declaration
├── src/
│   ├── main.c                      # Program entry point (interactive banner check)
│   ├── shell/
│   │   ├── shell.c                 # Interactive/piped input loop and multi-line quotes
│   │   └── history.c               # History storage, history built-in, arrow-key editor
│   ├── parser/
│   │   ├── tokenizer.c             # Quote/operator-aware lexical tokenizer
│   │   └── parser.c                # Command assembly, fast path, CommandType classifier
│   ├── executor/
│   │   ├── executor.c              # fork(), execvp(), waitpid(), parent/child dispatch
│   │   └── redirection.c           # Redirection parsing, open()/dup2()/close(), FD backup
│   ├── builtins/
│   │   ├── builtins.c              # Built-in router
│   │   ├── shell_builtins.c        # cd and exit implementations
│   │   ├── manual.c                # Custom manual pages + system man(1) handoff
│   │   ├── dir_manager.c           # myls -F, mydu [-n], InodeSet, PathStack
│   │   └── file_ops.c              # mylink, mysymlink, myreadlink, mychmod, myumask, myunlink
│   └── benchmark/
│       └── benchmark.c             # 4-method copy benchmark and byte-level verifier
└── tests/
    ├── test_suite.sh               # Automated test suite (10 mandatory + 3 bonus tests)
    ├── test_unlink_open.c          # Standalone open-FD survival after unlink() test
    ├── run_experiments.sh          # Automated E1–E4 experimental measurement runner
    ├── results/                    # Generated experiment_results.txt output
    ├── testdata/                   # Test fixture inputs
    └── expected/                   # Expected reference outputs
```

---

## Build & Run Instructions

### Prerequisites
- Linux / POSIX environment (tested on Linux GCC and macOS)
- `gcc`, `make`, `bash` (no external libraries required)

### Building
```bash
make          # Compiles all modules with -Wall -Wextra -Wpedantic -> ./minishell
make run      # Builds (if needed) and starts ./minishell
make clean    # Removes ./minishell and all .o object files
```

### Interactive Terminal Controls
When running in an interactive terminal (`isatty(STDIN_FILENO) == 1`):
- **`↑` / `↓`**: Navigate previous/next commands in session history (preserves current draft line)
- **`←` / `→`**: Move cursor left/right within the current line
- **`Backspace` / `Delete`**: Edit characters at cursor
- **`Ctrl+C`**: Cancel the current input line without exiting the shell
- **`Ctrl+D`**: Exit cleanly on an empty line
- **Multi-line quotes**: Unclosed `'` or `"` automatically prompts with `> ` until closed

*(When stdin is piped or redirected from a script/file, `minishell` automatically disables the banner, prompt, and `termios` raw mode so automated test outputs remain completely clean.)*

---

## Supported Built-in Commands

### 1. Shell Built-ins *(Parent Process)*
| Command | Usage | System Calls | Description |
| :--- | :--- | :--- | :--- |
| `cd` | `cd [dir]` | `chdir()`, `getenv()` | Changes the shell's working directory (`$HOME` if omitted). |
| `exit` | `exit` | — | Frees resources and exits the shell loop cleanly. |
| `myumask` | `myumask [mask]` | `umask()` | Displays or updates the parent shell's creation mask (octal `0000`–`0777`) and prints effective file (`0666 & ~mask`) and directory (`0777 & ~mask`) permissions. |
| `history` | `history [-c]` | — | Displays numbered command history (`-c` clears session history). |

### 2. Directory & Inode Analysis *(Child Process)*
| Command | Usage | System Calls | Description |
| :--- | :--- | :--- | :--- |
| `myls` | `myls [-F] [-a] [dir]` | `opendir()`, `readdir()`, `lstat()`, `closedir()` | Lists directory entries in sorted alphabetical order (`qsort`). `-F` appends `/` (directory), `@` (symbolic link via `lstat()`), and `*` (executable regular file). `-a` includes hidden dotfiles. |
| `mydu` | `mydu [-n] [dir]` | `opendir()`, `readdir()`, `lstat()`, `closedir()` | Recursively sums logical sizes (`st_size`) of regular files in bytes and KiB/MiB, reporting file/directory/error counts. Skips `.` and `..`, never follows symlinks, tracks `(st_dev, st_ino)` for hard links and directories, and keeps at most **1 open `DIR*` stream** via an explicit path stack. `-n` disables hard-link deduplication (Experiment E3). |

### 3. File & Link Operations *(Child Process)*
| Command | Usage | System Calls | Description |
| :--- | :--- | :--- | :--- |
| `mylink` | `mylink src dst` | `link()` | Creates a hard link sharing the same `(st_dev, st_ino)`. |
| `mysymlink` | `mysymlink target link_name` | `symlink()` | Creates a symbolic link pointing to `target`. |
| `myreadlink` | `myreadlink link_name` | `readlink()` | Reads a symlink target into a dynamically growing buffer, NUL-terminates it, and prints it. |
| `mychmod` | `mychmod mode file` | `chmod()` | Sets permission bits from a strictly validated octal mode (`0000`–`7777`). |
| `myunlink` | `myunlink file` | `unlink()` | Removes `file` from its directory entries. |

### 4. I/O Buffering Benchmark & Built-in Manual *(Child Process)*
| Command | Usage | System Calls / APIs | Description |
| :--- | :--- | :--- | :--- |
| `mycat_bench` | `mycat_bench <src> <prefix>`<br>`mycat_bench -m <method> [-b <bytes>] [-v] <src> <dst>` | `open()`, `read()`, `write()`, `close()`, `fopen()`, `fgetc()`, `fputc()`, `fread()`, `fwrite()`, `fflush()`, `fclose()` | Copies `src` to freshly recreated target files using 4 methods (`sys_byte`, `sys_buf`, `stdio_char` with `int`, `stdio_buf`) across `128 B`, `1 KiB`, `8 KiB`, and `64 KiB` buffers. Rejects copying a file onto itself and verifies byte-for-byte identity. |
| `man` | `man [command]` | `execvp()` (fallback) | Displays built-in manual pages for all custom commands (`man` alone prints the index); delegates system commands (`man ls`, `man 2 dup2`) to system `man(1)`. |

---

## Redirection Operators & Examples

All redirection operators are parsed into an ordered list and applied strictly **from left to right**:

| Operator | Behaviour | Example |
| :--- | :--- | :--- |
| `>` | Redirect `stdout` (fd 1) to file (create / truncate) | `echo test > out.txt` |
| `>>` | Append `stdout` (fd 1) to end of file | `echo more >> out.txt` |
| `<` | Redirect `stdin` (fd 0) from file | `cat < input.txt` |
| `2>` | Redirect `stderr` (fd 2) to file | `ls nonexistent 2> err.txt` |
| `2>&1` | Duplicate current `stdout` target onto `stderr` | `./program > out.txt 2>&1` |
| `N>` | Redirect file descriptor `N` (e.g., `3>`, `9>`) to file | `sh -c 'echo hi >&9' 9> fd9.txt` |

### Left-to-Right Order Comparison (RQ1 & H4)
Suppose `./program` writes `"OUT"` to `stdout` (fd 1) and `"ERR"` to `stderr` (fd 2):

```bash
# Case 1: stdout -> out.txt first, THEN stderr -> current stdout (out.txt)
./program > out.txt 2>&1
# Result: Terminal receives nothing; out.txt contains BOTH "OUT" and "ERR".

# Case 2: stderr -> current stdout (terminal) first, THEN stdout -> out.txt
./program 2>&1 > out.txt
# Result: Terminal stdout receives "ERR"; out.txt contains ONLY "OUT".
```

### Usage Examples Inside `minishell`
```bash
minishell> echo "hello world" > "my file.txt"
minishell> myls -F src > listing.txt
minishell> mydu test_tree
minishell> mydu -n test_tree
minishell> mylink orig.txt hard.txt
minishell> mysymlink orig.txt sym.txt
minishell> myreadlink sym.txt
minishell> mychmod 0750 orig.txt
minishell> myumask 0027
minishell> mycat_bench -m sys_buf -b 8192 -v data20m.bin copy_8k.bin
minishell> man mydu
minishell> history
minishell> exit
```

---

## Automated Tests & Experimental Evaluation

### 1. Automated Test Suite (`tests/test_suite.sh`)
Runs entirely inside a temporary directory (`mktemp -d`), requires no root privileges, cleans up on exit, and prints automatic `PASS`/`FAIL` results for all **10 mandatory scenarios (PDF Section 7.1)** plus **3 bonus checks**:

1. External command execution and `waitpid()`
2. Output truncation (`>`) and append (`>>`)
3. Standard input redirection (`<`)
4. Redirection order (`> file 2>&1` vs `2>&1 > file`)
5. Custom descriptor redirection (`3>` and `9>`)
6. `myls -F` classification (`/`, `@`, `*`, regular) and alphabetical sorting
7. `mydu` vs `mydu -n` on nested directories with hard links and a symlink cycle
8. `mylink`, `mysymlink`, `myreadlink`, `mychmod`, `myumask`, `myunlink`
9. Standalone `unlink()` with open file descriptor (`tests/test_unlink_open.c`)
10. `mycat_bench` 4-method (10 configurations) byte-for-byte verification
- **Bonus A–C:** Syntax error recovery, `cd` / `man` / `history` with redirection, and `mydu` error tolerance on `chmod 000` directories

```bash
chmod +x tests/test_suite.sh
./tests/test_suite.sh
```

### 2. Experimental Runner (`tests/run_experiments.sh`)
Executes all four academic experiments (**E1–E4**) under controlled conditions, captures hardware/OS/filesystem metadata, runs 3 repetitions per measurement via `bash` `time` (1 ms resolution, recording `real`, `user`, `sys`, and means), verifies every benchmark output with `cmp`, and writes all tables to `tests/results/experiment_results.txt`:

- **E1 (RQ1 & H4):** Redirection order targets and file contents
- **E2 (RQ2):** `mydu` scaling across varying file counts (`200`–`5,000`), depths (`5`–`100`), and permission errors
- **E3 (RQ3 & H3):** `mydu` vs `mydu -n` hard-link inflation comparison
- **E4 (RQ4, H1, H2):** 20 MiB file copy benchmark across all 10 method/buffer combinations (3 runs each)

```bash
chmod +x tests/run_experiments.sh
./tests/run_experiments.sh
cat tests/results/experiment_results.txt
```

---

## Resource Management & Safety Guarantees

- **Zero compiler warnings:** Cleanly compiles with `gcc -Wall -Wextra -Wpedantic`.
- **Dynamic memory safety:** Every `malloc`/`calloc`/`realloc` return value is checked; temporary pointers prevent leaks on `realloc()` failure; all allocations are freed on every control-flow path.
- **File descriptor hygiene:** Temporary redirection FDs are closed (`if (fd != src_fd) close(fd)` so `3>` never closes itself); parent built-in redirections use `fcntl(orig_fd, F_DUPFD, 64)` backups and always restore original FDs.
- **Bounded `DIR*` streams:** `mydu` closes each directory stream with `closedir()` before descending into queued subdirectories (`<= 1` open `DIR*` stream at any depth).
- **Safe copy guard:** `mycat_bench` compares `(st_dev, st_ino)` to prevent copying a file onto itself and recreates leftover targets before each run.

---

## Known Limitations & Design Decisions

- **Out-of-scope POSIX shell features:** Pipes (`|`), background execution (`&`), job control, wildcard/glob expansion (`*`), and shell variable expansion (`$VAR`) are outside the mandatory project scope.
- **Commandless redirections:** Entering a redirection without a command (e.g., `> out.txt`) is intentionally reported as a syntax error (`missing command before redirection`) rather than silently creating an empty file.
- **Per-command token/argument caps:** Commands support up to `MAX_TOKENS = 256`, `MAX_ARGS = 128`, and `MAX_REDIRECTIONS = 64` (input line length itself grows dynamically from 1024 bytes via `realloc()`).
- **Short-read/write handling:** System-call copy loops handle partial reads/writes and report errors explicitly; `stdio` copy paths call `fflush()` and check `ferror()` prior to `fclose()`.
