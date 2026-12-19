#!/usr/bin/env bash
# Automated Test Suite for Custom Mini-Shell and File System Analysis Tool
# Uses fixture inputs from tests/testdata/ and reference outputs from tests/expected/.
# Runs strictly inside a temporary directory without modifying existing user files
# or requiring root privileges (PDF Section 7 & 7.1).

set -u

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
MINISHELL="$PROJECT_DIR/minishell"
UNLINK_SRC="$SCRIPT_DIR/test_unlink_open.c"
TESTDATA_DIR="$SCRIPT_DIR/testdata"
EXPECTED_DIR="$SCRIPT_DIR/expected"

PASS_COUNT=0
FAIL_COUNT=0
FAILED_TESTS=()

TMPDIR_WORK="$(mktemp -d "${TMPDIR:-/tmp}/minishell_suite.XXXXXX")"
UNREADABLE_DIR=""

cleanup() {
    if [[ -n "$UNREADABLE_DIR" && -e "$UNREADABLE_DIR" ]]; then
        chmod 0755 "$UNREADABLE_DIR" 2>/dev/null || true
    fi
    rm -rf "$TMPDIR_WORK"
}
trap cleanup EXIT

pass() {
    echo "[PASS] $1"
    PASS_COUNT=$((PASS_COUNT + 1))
}

fail() {
    echo "[FAIL] $1"
    if [[ -n "${2:-}" ]]; then
        echo "       Detail: $2"
    fi
    FAIL_COUNT=$((FAIL_COUNT + 1))
    FAILED_TESTS+=("$1")
}

run_shell() {
    local cmds="$1"
    local out_file="$2"
    local err_file="$3"
    (cd "$TMPDIR_WORK" && printf '%s\n' "$cmds" | "$MINISHELL" >"$out_file" 2>"$err_file")
}

if [[ ! -x "$MINISHELL" ]]; then
    echo "Building minishell first..."
    if ! make -C "$PROJECT_DIR" all; then
        echo "[FAIL] Build failed"
        exit 1
    fi
fi

echo "============================================================"
echo "  Running Automated Test Suite (Temp Dir: $TMPDIR_WORK)"
echo "============================================================"

# ----------------------------------------------------------------------------
# Scenario 1: External command execution and waiting for child completion
# ----------------------------------------------------------------------------
run_shell "echo hello_world" "$TMPDIR_WORK/t1.out" "$TMPDIR_WORK/t1.err"
if [[ "$(cat "$TMPDIR_WORK/t1.out")" == "hello_world" && ! -s "$TMPDIR_WORK/t1.err" ]]; then
    pass "1. External command execution and waitpid()"
else
    fail "1. External command execution and waitpid()" "out='$(cat "$TMPDIR_WORK/t1.out")' err='$(cat "$TMPDIR_WORK/t1.err")'"
fi

# ----------------------------------------------------------------------------
# Scenario 2: Writing (>) and appending (>>) to a file (vs expected/redirection_append.txt)
# ----------------------------------------------------------------------------
run_shell $'echo test > out.txt\necho more >> out.txt' "$TMPDIR_WORK/t2.out" "$TMPDIR_WORK/t2.err"
if [[ -f "$TMPDIR_WORK/out.txt" ]] && cmp -s "$EXPECTED_DIR/redirection_append.txt" "$TMPDIR_WORK/out.txt" && [[ ! -s "$TMPDIR_WORK/t2.err" ]]; then
    pass "2. Output redirection (>) and append (>>)"
else
    fail "2. Output redirection (>) and append (>>)" "out.txt did not match expected/redirection_append.txt"
fi

# ----------------------------------------------------------------------------
# Scenario 3: Standard input redirection (<) using testdata/input.txt
# ----------------------------------------------------------------------------
cp "$TESTDATA_DIR/input.txt" "$TMPDIR_WORK/input.txt"
run_shell "cat < input.txt" "$TMPDIR_WORK/t3.out" "$TMPDIR_WORK/t3.err"
if cmp -s "$TESTDATA_DIR/input.txt" "$TMPDIR_WORK/t3.out" && [[ ! -s "$TMPDIR_WORK/t3.err" ]]; then
    pass "3. Standard input redirection (<)"
else
    fail "3. Standard input redirection (<)" "stdout did not match testdata/input.txt"
fi

# ----------------------------------------------------------------------------
# Scenario 4: Redirection order (> file 2>&1 vs 2>&1 > file) using testdata/emit_both.sh
# ----------------------------------------------------------------------------
cp "$TESTDATA_DIR/emit_both.sh" "$TMPDIR_WORK/emit_both.sh"
chmod 0755 "$TMPDIR_WORK/emit_both.sh"

run_shell "./emit_both.sh > both.txt 2>&1" "$TMPDIR_WORK/t4a.out" "$TMPDIR_WORK/t4a.err"
run_shell "./emit_both.sh 2>&1 > only_out.txt" "$TMPDIR_WORK/t4b.out" "$TMPDIR_WORK/t4b.err"

ok4=1
if [[ -s "$TMPDIR_WORK/t4a.out" || -s "$TMPDIR_WORK/t4a.err" ]]; then ok4=0; fi
if ! cmp -s "$EXPECTED_DIR/e1_both.txt" "$TMPDIR_WORK/both.txt"; then ok4=0; fi
if ! cmp -s "$EXPECTED_DIR/e1_only_err.txt" "$TMPDIR_WORK/t4b.out" || [[ -s "$TMPDIR_WORK/t4b.err" ]]; then ok4=0; fi
if ! cmp -s "$EXPECTED_DIR/e1_only_out.txt" "$TMPDIR_WORK/only_out.txt"; then ok4=0; fi

if [[ "$ok4" -eq 1 ]]; then
    pass "4. Redirection order (> file 2>&1 vs 2>&1 > file)"
else
    fail "4. Redirection order (> file 2>&1 vs 2>&1 > file)" "both='$(cat "$TMPDIR_WORK/both.txt" 2>/dev/null)' t4b.out='$(cat "$TMPDIR_WORK/t4b.out")' only_out='$(cat "$TMPDIR_WORK/only_out.txt" 2>/dev/null)'"
fi

# ----------------------------------------------------------------------------
# Scenario 5: Custom FD redirection (3> and 9>)
# ----------------------------------------------------------------------------
run_shell $'sh -c \'echo fd3_msg >&3\' 3> fd3.txt\nsh -c \'echo fd9_msg >&9\' 9> fd9.txt' "$TMPDIR_WORK/t5.out" "$TMPDIR_WORK/t5.err"
if [[ "$(cat "$TMPDIR_WORK/fd3.txt" 2>/dev/null)" == "fd3_msg" && "$(cat "$TMPDIR_WORK/fd9.txt" 2>/dev/null)" == "fd9_msg" && ! -s "$TMPDIR_WORK/t5.err" ]]; then
    pass "5. Custom file descriptor redirection (3> and 9>)"
else
    fail "5. Custom file descriptor redirection (3> and 9>)" "fd3='$(cat "$TMPDIR_WORK/fd3.txt" 2>/dev/null)' fd9='$(cat "$TMPDIR_WORK/fd9.txt" 2>/dev/null)' err='$(cat "$TMPDIR_WORK/t5.err")'"
fi

# ----------------------------------------------------------------------------
# Scenario 6: myls -F classification (vs expected/myls_F.txt)
# ----------------------------------------------------------------------------
mkdir -p "$TMPDIR_WORK/ls_test/b_subdir"
printf 'hello' > "$TMPDIR_WORK/ls_test/c_regular.txt"
printf '#!/bin/sh\n' > "$TMPDIR_WORK/ls_test/a_script.sh"
chmod 0755 "$TMPDIR_WORK/ls_test/a_script.sh"
ln -s c_regular.txt "$TMPDIR_WORK/ls_test/d_symlink"
ln -s b_subdir "$TMPDIR_WORK/ls_test/e_dirlink"

run_shell "myls -F ls_test" "$TMPDIR_WORK/t6.out" "$TMPDIR_WORK/t6.err"
if cmp -s "$EXPECTED_DIR/myls_F.txt" "$TMPDIR_WORK/t6.out" && [[ ! -s "$TMPDIR_WORK/t6.err" ]]; then
    pass "6. myls -F file-type classification and sorting"
else
    fail "6. myls -F file-type classification and sorting" "output did not match expected/myls_F.txt"
fi

# ----------------------------------------------------------------------------
# Scenario 7: mydu vs mydu -n on nested tree with hard links & symlink cycle
# ----------------------------------------------------------------------------
mkdir -p "$TMPDIR_WORK/du_tree/sub1/sub2"
dd if=/dev/zero of="$TMPDIR_WORK/du_tree/f1.bin" bs=1000 count=1 2>/dev/null
dd if=/dev/zero of="$TMPDIR_WORK/du_tree/sub1/f2.bin" bs=2048 count=1 2>/dev/null
ln "$TMPDIR_WORK/du_tree/sub1/f2.bin" "$TMPDIR_WORK/du_tree/sub1/sub2/f2_hl1.bin"
ln "$TMPDIR_WORK/du_tree/sub1/f2.bin" "$TMPDIR_WORK/du_tree/f2_hl2.bin"
ln -s "$TMPDIR_WORK/du_tree" "$TMPDIR_WORK/du_tree/sub1/sub2/cycle_link"

run_shell "mydu du_tree" "$TMPDIR_WORK/t7a.out" "$TMPDIR_WORK/t7a.err"
run_shell "mydu -n du_tree" "$TMPDIR_WORK/t7b.out" "$TMPDIR_WORK/t7b.err"

if grep -q "3048 bytes" "$TMPDIR_WORK/t7a.out" && grep -q "7144 bytes" "$TMPDIR_WORK/t7b.out" && [[ ! -s "$TMPDIR_WORK/t7a.err" && ! -s "$TMPDIR_WORK/t7b.err" ]]; then
    pass "7. mydu inode deduplication (3048 B) vs mydu -n (7144 B) + symlink cycle safety"
else
    fail "7. mydu inode deduplication vs mydu -n" "on='$(cat "$TMPDIR_WORK/t7a.out")' off='$(cat "$TMPDIR_WORK/t7b.out")'"
fi

# ----------------------------------------------------------------------------
# Scenario 8: mylink, mysymlink, myreadlink, mychmod, myumask, myunlink
# ----------------------------------------------------------------------------
cp "$TESTDATA_DIR/sample_link.txt" "$TMPDIR_WORK/orig_file.txt"
run_shell $'mylink orig_file.txt hard_file.txt\nmysymlink orig_file.txt sym_file.txt\nmyreadlink sym_file.txt\nmychmod 0750 orig_file.txt\nmyumask 0077\ntouch umask_file.txt\nmyunlink orig_file.txt' "$TMPDIR_WORK/t8.out" "$TMPDIR_WORK/t8.err"

ok8=1
if ! grep -q "^orig_file.txt$" "$TMPDIR_WORK/t8.out"; then ok8=0; fi
if [[ -e "$TMPDIR_WORK/orig_file.txt" ]]; then ok8=0; fi
if ! cmp -s "$TESTDATA_DIR/sample_link.txt" "$TMPDIR_WORK/hard_file.txt"; then ok8=0; fi

get_octal_mode() {
    if stat -c "%a" "$1" 2>/dev/null; then
        return 0
    fi
    stat -f "%Lp" "$1" 2>/dev/null
}
hard_mode="$(get_octal_mode "$TMPDIR_WORK/hard_file.txt")"
umask_mode="$(get_octal_mode "$TMPDIR_WORK/umask_file.txt")"
if [[ "$hard_mode" != "750" || "$umask_mode" != "600" || -s "$TMPDIR_WORK/t8.err" ]]; then ok8=0; fi

if [[ "$ok8" -eq 1 ]]; then
    pass "8. mylink, mysymlink, myreadlink, mychmod (750), myumask (600), myunlink"
else
    fail "8. File and link operations" "hard_mode=$hard_mode umask_mode=$umask_mode out='$(cat "$TMPDIR_WORK/t8.out")' err='$(cat "$TMPDIR_WORK/t8.err")'"
fi

# ----------------------------------------------------------------------------
# Scenario 9: Open file descriptor remains usable after unlink()
# ----------------------------------------------------------------------------
if gcc -Wall -Wextra -Wpedantic "$UNLINK_SRC" -o "$TMPDIR_WORK/test_unlink_open" 2>"$TMPDIR_WORK/t9.err" && \
   "$TMPDIR_WORK/test_unlink_open" "$TMPDIR_WORK/unlinked_open.txt" >"$TMPDIR_WORK/t9.out" 2>>"$TMPDIR_WORK/t9.err"; then
    pass "9. unlink() with open file descriptor remains readable until close()"
else
    fail "9. unlink() with open file descriptor" "$(cat "$TMPDIR_WORK/t9.err")"
fi

# ----------------------------------------------------------------------------
# Scenario 10: mycat_bench 4 methods produce identical output & error checks
# ----------------------------------------------------------------------------
dd if=/dev/urandom of="$TMPDIR_WORK/bench_src.bin" bs=1024 count=64 2>/dev/null
run_shell "mycat_bench bench_src.bin bench_out" "$TMPDIR_WORK/t10.out" "$TMPDIR_WORK/t10.err"

ok10=1
pass_lines="$(grep -c '^\[PASS\]' "$TMPDIR_WORK/t10.out" || true)"
if [[ "$pass_lines" -ne 10 || -s "$TMPDIR_WORK/t10.err" ]]; then ok10=0; fi
for suffix in _sys_1B _sys_128B _sys_1KiB _sys_8KiB _sys_64KiB _stdio_char _stdio_128B _stdio_1KiB _stdio_8KiB _stdio_64KiB; do
    if ! cmp -s "$TMPDIR_WORK/bench_src.bin" "$TMPDIR_WORK/bench_out$suffix"; then
        ok10=0
    fi
done

if [[ "$ok10" -eq 1 ]]; then
    pass "10. mycat_bench all 4 methods (10 configs) produce byte-identical copies"
else
    fail "10. mycat_bench output verification" "pass_lines=$pass_lines err='$(cat "$TMPDIR_WORK/t10.err")'"
fi

# ----------------------------------------------------------------------------
# Bonus Checks: Syntax error recovery, cd, history, man, unreadable dir in mydu
# ----------------------------------------------------------------------------
run_shell $'echo hi >\n> missing_cmd.txt\necho hi > > bad.txt\nnonexistent_xyz_cmd\necho recovered_ok' "$TMPDIR_WORK/tb1.out" "$TMPDIR_WORK/tb1.err"
if [[ "$(cat "$TMPDIR_WORK/tb1.out")" == "recovered_ok" && ! -e "$TMPDIR_WORK/missing_cmd.txt" && -s "$TMPDIR_WORK/tb1.err" ]]; then
    pass "Bonus A. Syntax/command error reporting and shell recovery"
else
    fail "Bonus A. Syntax/command error reporting and shell recovery" "out='$(cat "$TMPDIR_WORK/tb1.out")'"
fi

run_shell $'cd ls_test\npwd\nman myls > ../man_myls.txt\nhistory > ../hist_test.txt' "$TMPDIR_WORK/tb2.out" "$TMPDIR_WORK/tb2.err"
if grep -q "/ls_test$" "$TMPDIR_WORK/tb2.out" && grep -q "lstat(2)" "$TMPDIR_WORK/man_myls.txt" && grep -q "cd ls_test" "$TMPDIR_WORK/hist_test.txt"; then
    pass "Bonus B. Built-ins cd, man myls, and history with redirection"
else
    fail "Bonus B. Built-ins cd, man myls, and history" "err='$(cat "$TMPDIR_WORK/tb2.err")'"
fi

UNREADABLE_DIR="$TMPDIR_WORK/du_tree/no_access"
mkdir -p "$UNREADABLE_DIR"
chmod 000 "$UNREADABLE_DIR"
run_shell "mydu du_tree" "$TMPDIR_WORK/tb3.out" "$TMPDIR_WORK/tb3.err"
chmod 0755 "$UNREADABLE_DIR"
if grep -q "3048 bytes" "$TMPDIR_WORK/tb3.out" && grep -q "Errors: 1" "$TMPDIR_WORK/tb3.out" && grep -q "no_access" "$TMPDIR_WORK/tb3.err"; then
    pass "Bonus C. mydu reports unreadable directory and continues traversal"
else
    fail "Bonus C. mydu unreadable directory tolerance" "out='$(cat "$TMPDIR_WORK/tb3.out")' err='$(cat "$TMPDIR_WORK/tb3.err")'"
fi

echo "============================================================"
echo "  Summary: $PASS_COUNT PASSED, $FAIL_COUNT FAILED"
echo "============================================================"

if [[ "$FAIL_COUNT" -ne 0 ]]; then
    echo "Failed tests:"
    for t in "${FAILED_TESTS[@]}"; do
        echo "  - $t"
    done
    exit 1
fi

exit 0
