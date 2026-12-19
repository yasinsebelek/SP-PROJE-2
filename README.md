# Custom Mini-Shell and File System Analysis Tool (`minishell`)

Sakarya University — Software Engineering Department  
2026–2027 System Programming Term Project 2

A modular C/POSIX mini-shell and file system analysis tool supporting external command execution, left-to-right I/O redirections, interactive command history (with arrow-key navigation), built-in Unix-style manual pages, recursive directory/inode analysis, file/link operations, and a four-method I/O buffering benchmark.

---

## Architecture & Directory Structure

The application is structured into three clear layers (**Input & Parsing**, **Execution & Redirection**, and **Built-ins / File System / Benchmark**):

```text
SP-PROJE-2/
├── Makefile
├── README.md
├── doc/
│   └── Project_Report.pdf
├── include/
│   ├── shell.h
│   ├── history.h
│   ├── tokenizer.h
│   ├── parser.h
│   ├── executor.h
│   ├── redirection.h
│   ├── builtins.h
│   ├── manual.h
│   ├── dir_manager.h
│   ├── file_ops.h
│   └── benchmark.h
├── src/
│   ├── main.c
│   ├── shell/
│   │   ├── shell.c
│   │   └── history.c
│   ├── parser/
│   │   ├── tokenizer.c
│   │   └── parser.c
│   ├── executor/
│   │   ├── executor.c
│   │   └── redirection.c
│   ├── builtins/
│   │   ├── builtins.c
│   │   ├── shell_builtins.c
│   │   ├── manual.c
│   │   ├── dir_manager.c
│   │   └── file_ops.c
│   └── benchmark/
│       └── benchmark.c
└── tests/
    ├── test_suite.sh
    ├── test_unlink_open.c
    ├── run_experiments.sh
    ├── testdata/
    └── expected/
```

### Execution Model
- **Shell built-ins (`cd`, `exit`, `myumask`, `history`):** Executed in the **Parent Process** so shell state persists. When combined with redirections, affected file descriptors are temporarily saved (`fcntl`/`F_DUPFD`) and restored after execution.
- **Project built-ins (`myls`, `mydu`, `mylink`, `mysymlink`, `myreadlink`, `mychmod`, `myunlink`, `mycat_bench`, `man`):** Executed in a **Child Process** with full redirection support and explicit `fflush()` before `_exit()`.
- **External commands (`ls`, `cat`, `pwd`, `./program`, ...):** Executed via `fork()` → `apply_redirections()` → `execvp()`, with the parent waiting via `waitpid()`.

---

## Build & Run

Compiled with `gcc` using `-Wall -Wextra -Wpedantic` (zero warnings, no external libraries required):

```bash
make          # builds ./minishell
make run      # builds and launches ./minishell
make clean    # removes ./minishell and all .o object files
```

---

## Supported Built-in Commands

| Command | Usage | Description |
| :--- | :--- | :--- |
| `cd` | `cd [directory]` | Changes working directory (`$HOME` if omitted) via `chdir()`. |
| `exit` | `exit` | Exits the mini-shell cleanly after freeing resources. |
| `history` | `history [-c]` | Lists session command history (`-c` clears history). Up/Down arrows navigate history interactively via POSIX `termios`. |
| `man` | `man [command]` | Shows built-in manual pages for custom commands; delegates external commands (e.g., `man ls`) to system `man(1)`. |
| `myls` | `myls [-F] [-a] [directory]` | Alphabetically lists directory entries using `lstat()`. With `-F`: `/` directory, `@` symlink, `*` executable regular file. |
| `mydu` | `mydu [-n] [directory]` | Computes recursive total logical size (`st_size`, bytes and KiB/MiB). Tracks `(st_dev, st_ino)` for hard links (`-n` disables hard-link tracking) and directories, never follows symlinks, and keeps at most one open `DIR*` stream at any depth. |
| `mylink` | `mylink source target` | Creates a hard link via `link()`. |
| `mysymlink` | `mysymlink target link_name` | Creates a symbolic link via `symlink()`. |
| `myreadlink` | `myreadlink link_name` | Reads and prints the target of a symbolic link via `readlink()`. |
| `mychmod` | `mychmod octal_mode file` | Changes permission bits via `chmod()` (validated octal mode). |
| `myumask` | `myumask [octal_mask]` | Displays or updates the parent shell's creation mask via `umask()`. |
| `myunlink` | `myunlink file` | Removes a directory entry via `unlink()`. |
| `mycat_bench` | `mycat_bench <src> <target_prefix>`<br>`mycat_bench -m <method> [-b <bytes>] [-v] <src> <dst>` | Copies files using 4 methods (`sys_byte`, `sys_buf`, `stdio_char` with `int`, `stdio_buf`) across 128 B / 1 KiB / 8 KiB / 64 KiB buffers and verifies byte-for-byte identity. |

---

## Redirection Operators & Examples

All redirections are applied strictly **from left to right**:

| Operator | Behaviour | Example |
| :--- | :--- | :--- |
| `>` | Redirect stdout (create / truncate) | `echo test > out.txt` |
| `>>` | Redirect stdout (append) | `echo more >> out.txt` |
| `<` | Redirect stdin from file | `cat < input.txt` |
| `2>` | Redirect stderr to file | `ls nonexistent 2> err.txt` |
| `2>&1` | Redirect stderr to current stdout target | `./program > out.txt 2>&1` |
| `N>` | Redirect arbitrary file descriptor `N` | `sh -c 'echo hi >&9' 9> fd9.txt` |

### Left-to-Right Order Comparison (RQ1 / H4)
- `./program > out.txt 2>&1`: First redirects `stdout` (fd 1) to `out.txt`, then duplicates fd 1 onto `stderr` (fd 2) → **both stdout and stderr go to `out.txt`**.
- `./program 2>&1 > out.txt`: First duplicates current `stdout` (terminal) onto `stderr` (fd 2), then redirects `stdout` (fd 1) to `out.txt` → **stderr goes to terminal, stdout goes to `out.txt`**.

---

## Automated Tests & Experiments

### 1. Run Automated Test Suite (10 Mandatory Scenarios + Bonus)
Runs strictly inside an isolated temporary directory without root privileges:
```bash
chmod +x tests/test_suite.sh tests/run_experiments.sh
./tests/test_suite.sh
```

### 2. Run Full Experimental Suite (E1–E4) on Linux
Generates all test trees and a 20 MiB source file, runs repeated measurements (3 runs per configuration with `/usr/bin/time -p`), verifies byte-for-byte correctness, and saves all tables to `experiment_results.txt`:
```bash
./tests/run_experiments.sh
cat experiment_results.txt
```

---

## Known Limitations & Design Decisions
- **Out-of-scope shell features:** Pipes (`|`), background execution (`&`), job control, glob expansion (`*`), and shell variable expansion (`$VAR`) are intentionally outside the project scope.
- **Commandless redirections:** Entering a redirection without a command name (e.g., `> out.txt`) is reported as a syntax error rather than silently creating an empty file.
- **Buffer/argument bounds:** Up to `MAX_ARGS = 128` arguments and `MAX_REDIRECTIONS = 64` redirections per command; input lines grow dynamically starting from 1024 bytes via `realloc()`.
- **Same-file copy protection:** `mycat_bench` explicitly rejects copying a file onto itself (`st_dev` / `st_ino` check).
