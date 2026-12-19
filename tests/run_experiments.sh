#!/usr/bin/env bash
# Experimental Evaluation Runner (E1, E2, E3, E4) for Project 2 Technical Report.
# Run this on your target Linux machine:
#     ./tests/run_experiments.sh
# Outputs all measured tables and environment details to ./experiment_results.txt

set -u

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
MINISHELL="$PROJECT_DIR/minishell"
OUT_REPORT="$PROJECT_DIR/experiment_results.txt"

TMPDIR_EXP="$(mktemp -d "${TMPDIR:-/tmp}/minishell_exp.XXXXXX")"
UNREADABLE_DIRS=()

cleanup() {
    for d in "${UNREADABLE_DIRS[@]}"; do
        if [[ -e "$d" ]]; then
            chmod 0755 "$d" 2>/dev/null || true
        fi
    done
    rm -rf "$TMPDIR_EXP"
}
trap cleanup EXIT

# Rebuild cleanly first
echo "Building minishell..."
make -C "$PROJECT_DIR" clean >/dev/null
make -C "$PROJECT_DIR" all

# Choose timing command: prefer /usr/bin/time -p, fallback to bash time -p
if [[ -x /usr/bin/time ]]; then
    TIME_MODE="external"
    TIME_DESC="/usr/bin/time -p (measures full process wall/user/sys time including write, fflush, and close)"
else
    TIME_MODE="bash"
    TIME_DESC="bash builtin time -p (measures full process wall/user/sys time including write, fflush, and close)"
fi

# Runs a minishell command string and prints "real user sys" (in seconds)
measure_minishell_cmd() {
    local cmd_str="$1"
    local work_dir="$2"
    local time_out="$TMPDIR_EXP/time_capture.txt"

    if [[ "$TIME_MODE" == "external" ]]; then
        (cd "$work_dir" && /usr/bin/time -p "$MINISHELL" <<<"$cmd_str" >/dev/null 2>"$time_out")
    else
        (
            cd "$work_dir"
            TIMEFORMAT=$'real %3R\nuser %3U\nsys %3S'
            { time "$MINISHELL" <<<"$cmd_str" >/dev/null; } 2>"$time_out"
        )
    fi

    local r u s
    r="$(awk '/^real/{print $2}' "$time_out" | tail -n 1)"
    u="$(awk '/^user/{print $2}' "$time_out" | tail -n 1)"
    s="$(awk '/^sys/{print $2}' "$time_out" | tail -n 1)"
    echo "${r:-0.00} ${u:-0.00} ${s:-0.00}"
}

calc_mean3() {
    awk -v a="$1" -v b="$2" -v c="$3" 'BEGIN { printf "%.3f", (a + b + c) / 3.0 }'
}

{
    echo "========================================================================"
    echo "  SYSTEM PROGRAMMING PROJECT 2 — EXPERIMENTAL RESULTS (E1 - E4)"
    echo "========================================================================"
    echo "Date: $(date)"
    echo ""
    echo "--- Experimental Environment ---"
    echo "OS / Kernel : $(uname -a)"
    if [[ -f /etc/os-release ]]; then
        grep -E '^(PRETTY_NAME|VERSION)=' /etc/os-release || true
    fi
    if command -v lscpu >/dev/null 2>&1; then
        lscpu | grep -E 'Model name|CPU\(s\):|Architecture' || true
    elif command -v sysctl >/dev/null 2>&1; then
        echo "CPU         : $(sysctl -n machdep.cpu.brand_string 2>/dev/null || uname -m)"
    fi
    if command -v free >/dev/null 2>&1; then
        echo "Memory      : $(free -h | awk '/^Mem:/{print $2}')"
    fi
    echo "Compiler    : $(gcc --version | head -n 1)"
    echo "Filesystem  : $(df -T "$TMPDIR_EXP" 2>/dev/null | tail -n 1 || df -h "$TMPDIR_EXP" | tail -n 1)"
    echo "Timing Tool : $TIME_DESC"
    echo ""
} > "$OUT_REPORT"

# ============================================================================
# E1: Redirection Order (RQ1 & H4)
# ============================================================================
echo "[E1] Running redirection order experiments..."
cat > "$TMPDIR_EXP/e1_prog.sh" <<'EOF'
#!/bin/sh
echo "STDOUT_DATA"
echo "STDERR_DATA" >&2
EOF
chmod 0755 "$TMPDIR_EXP/e1_prog.sh"

{
    echo "========================================================================"
    echo "  EXPERIMENT E1 — Redirection Order (RQ1 & H4)"
    echo "========================================================================"
    printf "%-36s | %-15s | %-15s | %s\n" "Command" "Terminal stdout" "Terminal stderr" "File contents"
    echo "--------------------------------------------------------------------------------------------------------"

    # Case 1: > e1_a.txt 2>&1
    (cd "$TMPDIR_EXP" && printf './e1_prog.sh > e1_a.txt 2>&1\n' | "$MINISHELL" >e1_1.out 2>e1_1.err)
    printf "%-36s | %-15s | %-15s | %s\n" \
        "./e1_prog.sh > out.txt 2>&1" \
        "$(tr '\n' ' ' < "$TMPDIR_EXP/e1_1.out" | sed 's/ $//; s/^$/(empty)/')" \
        "$(tr '\n' ' ' < "$TMPDIR_EXP/e1_1.err" | sed 's/ $//; s/^$/(empty)/')" \
        "$(tr '\n' ' ' < "$TMPDIR_EXP/e1_a.txt" | sed 's/ $//')"

    # Case 2: 2>&1 > e1_b.txt
    (cd "$TMPDIR_EXP" && printf './e1_prog.sh 2>&1 > e1_b.txt\n' | "$MINISHELL" >e1_2.out 2>e1_2.err)
    printf "%-36s | %-15s | %-15s | %s\n" \
        "./e1_prog.sh 2>&1 > out.txt" \
        "$(tr '\n' ' ' < "$TMPDIR_EXP/e1_2.out" | sed 's/ $//; s/^$/(empty)/')" \
        "$(tr '\n' ' ' < "$TMPDIR_EXP/e1_2.err" | sed 's/ $//; s/^$/(empty)/')" \
        "$(tr '\n' ' ' < "$TMPDIR_EXP/e1_b.txt" | sed 's/ $//')"

    # Case 3: > e1_c.txt
    (cd "$TMPDIR_EXP" && printf './e1_prog.sh > e1_c.txt\n' | "$MINISHELL" >e1_3.out 2>e1_3.err)
    printf "%-36s | %-15s | %-15s | %s\n" \
        "./e1_prog.sh > out.txt" \
        "$(tr '\n' ' ' < "$TMPDIR_EXP/e1_3.out" | sed 's/ $//; s/^$/(empty)/')" \
        "$(tr '\n' ' ' < "$TMPDIR_EXP/e1_3.err" | sed 's/ $//; s/^$/(empty)/')" \
        "$(tr '\n' ' ' < "$TMPDIR_EXP/e1_c.txt" | sed 's/ $//')"

    # Case 4: 2> e1_d.txt
    (cd "$TMPDIR_EXP" && printf './e1_prog.sh 2> e1_d.txt\n' | "$MINISHELL" >e1_4.out 2>e1_4.err)
    printf "%-36s | %-15s | %-15s | %s\n" \
        "./e1_prog.sh 2> err.txt" \
        "$(tr '\n' ' ' < "$TMPDIR_EXP/e1_4.out" | sed 's/ $//; s/^$/(empty)/')" \
        "$(tr '\n' ' ' < "$TMPDIR_EXP/e1_4.err" | sed 's/ $//; s/^$/(empty)/')" \
        "$(tr '\n' ' ' < "$TMPDIR_EXP/e1_d.txt" | sed 's/ $//')"

    # Case 5: 3> fd3.txt and 9> fd9.txt
    (cd "$TMPDIR_EXP" && printf "sh -c 'echo FD3_OK >&3' 3> e1_fd3.txt\n" | "$MINISHELL" >e1_5.out 2>e1_5.err)
    printf "%-36s | %-15s | %-15s | %s\n" \
        "cmd 3> fd3.txt" \
        "$(tr '\n' ' ' < "$TMPDIR_EXP/e1_5.out" | sed 's/ $//; s/^$/(empty)/')" \
        "$(tr '\n' ' ' < "$TMPDIR_EXP/e1_5.err" | sed 's/ $//; s/^$/(empty)/')" \
        "$(tr '\n' ' ' < "$TMPDIR_EXP/e1_fd3.txt" | sed 's/ $//')"

    (cd "$TMPDIR_EXP" && printf "sh -c 'echo FD9_OK >&9' 9> e1_fd9.txt\n" | "$MINISHELL" >e1_6.out 2>e1_6.err)
    printf "%-36s | %-15s | %-15s | %s\n" \
        "cmd 9> fd9.txt" \
        "$(tr '\n' ' ' < "$TMPDIR_EXP/e1_6.out" | sed 's/ $//; s/^$/(empty)/')" \
        "$(tr '\n' ' ' < "$TMPDIR_EXP/e1_6.err" | sed 's/ $//; s/^$/(empty)/')" \
        "$(tr '\n' ' ' < "$TMPDIR_EXP/e1_fd9.txt" | sed 's/ $//')"
    echo ""
} >> "$OUT_REPORT"

# ============================================================================
# E2: Directory Traversal Scaling (RQ2)
# ============================================================================
echo "[E2] Generating directory trees and measuring mydu traversal..."

build_tree() {
    local root="$1"
    local num_files="$2"
    local depth="$3"
    local unreadable="$4"

    mkdir -p "$root"
    local dirs=("$root")
    local cur="$root"
    for ((d = 1; d < depth; d++)); do
        cur="$cur/lvl_$d"
        mkdir -p "$cur"
        dirs+=("$cur")
    done

    local ndirs="${#dirs[@]}"
    for ((f = 0; f < num_files; f++)); do
        local target_dir="${dirs[$((f % ndirs))]}"
        printf '0123456789abcdef' > "$target_dir/file_$f.dat"
    done

    for ((u = 0; u < unreadable; u++)); do
        local udir="$root/no_perm_$u"
        mkdir -p "$udir"
        chmod 000 "$udir"
        UNREADABLE_DIRS+=("$udir")
    done
}

{
    echo "========================================================================"
    echo "  EXPERIMENT E2 — Directory Traversal Behaviour (RQ2, 3 runs each)"
    echo "========================================================================"
    printf "%-24s | %6s | %6s | %6s | %7s | %7s | %7s | %7s | %7s | %7s\n" \
        "Scenario" "Files" "Dirs" "Errors" "Real1" "Real2" "Real3" "Mean(s)" "User(s)" "Sys(s)"
    echo "------------------------------------------------------------------------------------------------------------------------"
} >> "$OUT_REPORT"

run_e2_case() {
    local label="$1"
    local dir_name="$2"
    local nfiles="$3"
    local depth="$4"
    local nunread="$5"

    build_tree "$TMPDIR_EXP/$dir_name" "$nfiles" "$depth" "$nunread"

    local summary
    summary="$(cd "$TMPDIR_EXP" && printf "mydu %s\n" "$dir_name" | "$MINISHELL" 2>/dev/null)"
    local fcnt dcnt ecnt
    fcnt="$(echo "$summary" | sed -n 's/.*Files: \([0-9]*\).*/\1/p')"
    dcnt="$(echo "$summary" | sed -n 's/.*Directories: \([0-9]*\).*/\1/p')"
    ecnt="$(echo "$summary" | sed -n 's/.*Errors: \([0-9]*\).*/\1/p')"

    read -r r1 u1 s1 <<< "$(measure_minishell_cmd "mydu $dir_name" "$TMPDIR_EXP")"
    read -r r2 u2 s2 <<< "$(measure_minishell_cmd "mydu $dir_name" "$TMPDIR_EXP")"
    read -r r3 u3 s3 <<< "$(measure_minishell_cmd "mydu $dir_name" "$TMPDIR_EXP")"

    local rm um sm
    rm="$(calc_mean3 "$r1" "$r2" "$r3")"
    um="$(calc_mean3 "$u1" "$u2" "$u3")"
    sm="$(calc_mean3 "$s1" "$s2" "$s3")"

    printf "%-24s | %6s | %6s | %6s | %7s | %7s | %7s | %7s | %7s | %7s\n" \
        "$label" "${fcnt:-0}" "${dcnt:-0}" "${ecnt:-0}" "$r1" "$r2" "$r3" "$rm" "$um" "$sm" >> "$OUT_REPORT"
}

run_e2_case "200 files, depth 5"      "e2_200_d5"     200   5   0
run_e2_case "1000 files, depth 10"    "e2_1000_d10"   1000  10  0
run_e2_case "5000 files, depth 20"    "e2_5000_d20"   5000  20  0
run_e2_case "5000 files, depth 100"   "e2_5000_d100"  5000  100 0
run_e2_case "1000 files + 2 perm err" "e2_1000_err"   1000  10  2
echo "" >> "$OUT_REPORT"

# ============================================================================
# E3: Hard-Link Inode Tracking Effect (RQ3 & H3)
# ============================================================================
echo "[E3] Measuring inode tracking effect (mydu vs mydu -n)..."

mkdir -p "$TMPDIR_EXP/e3_no_hl/sub" "$TMPDIR_EXP/e3_with_hl/sub1" "$TMPDIR_EXP/e3_with_hl/sub2"
for ((i = 1; i <= 10; i++)); do
    dd if=/dev/zero of="$TMPDIR_EXP/e3_no_hl/f$i.bin" bs=10240 count=1 2>/dev/null
    dd if=/dev/zero of="$TMPDIR_EXP/e3_with_hl/f$i.bin" bs=10240 count=1 2>/dev/null
    ln "$TMPDIR_EXP/e3_with_hl/f$i.bin" "$TMPDIR_EXP/e3_with_hl/sub1/hl1_$i.bin"
    ln "$TMPDIR_EXP/e3_with_hl/f$i.bin" "$TMPDIR_EXP/e3_with_hl/sub2/hl2_$i.bin"
    ln "$TMPDIR_EXP/e3_with_hl/f$i.bin" "$TMPDIR_EXP/e3_with_hl/sub2/hl3_$i.bin"
done

{
    echo "========================================================================"
    echo "  EXPERIMENT E3 — Hard-Link Inode Tracking Effect (RQ3 & H3)"
    echo "========================================================================"
    echo "Expected true logical size for both trees: 10 files x 10,240 bytes = 102,400 bytes (100.00 KiB)"
    echo ""
    echo "[Tree A: No hard links (10 entries)]"
    echo "  mydu    : $(cd "$TMPDIR_EXP" && printf 'mydu e3_no_hl\n' | "$MINISHELL" | tr '\n' ' ')"
    echo "  mydu -n : $(cd "$TMPDIR_EXP" && printf 'mydu -n e3_no_hl\n' | "$MINISHELL" | tr '\n' ' ')"
    echo ""
    echo "[Tree B: With hard links (10 original files + 30 hard links = 40 entries)]"
    echo "  mydu    : $(cd "$TMPDIR_EXP" && printf 'mydu e3_with_hl\n' | "$MINISHELL" | tr '\n' ' ')"
    echo "  mydu -n : $(cd "$TMPDIR_EXP" && printf 'mydu -n e3_with_hl\n' | "$MINISHELL" | tr '\n' ' ')"
    echo ""
} >> "$OUT_REPORT"

# ============================================================================
# E4: I/O Buffering Copy Benchmark (RQ4, H1, H2) — 20 MiB source, 3 runs each
# ============================================================================
echo "[E4] Creating 20 MiB source file and running 4-method benchmark (3 runs each)..."
echo "     NOTE: 'read/write - 1 byte' copies 20 MiB 1 byte at a time (~42M syscalls/run)."
echo "     This method may take 1-3 minutes in total; please wait patiently."

SRC20="$TMPDIR_EXP/source_20mib.bin"
dd if=/dev/urandom of="$SRC20" bs=1048576 count=20 2>/dev/null
SRC20_BYTES="$(wc -c < "$SRC20" | tr -d ' ')"

{
    echo "========================================================================"
    echo "  EXPERIMENT E4 — Copy Performance Benchmark (RQ4, H1, H2)"
    echo "========================================================================"
    echo "Source file size: $SRC20_BYTES bytes (20.00 MiB)"
    echo "Measurement covers: process launch + copy + explicit fflush() + fclose()/close()"
    echo ""
    printf "%-24s | %7s | %7s | %7s | %8s | %8s | %8s | %s\n" \
        "Method / Buffer" "Real 1" "Real 2" "Real 3" "RealMean" "UserMean" "SysMean" "Verify"
    echo "--------------------------------------------------------------------------------------------------------"
} >> "$OUT_REPORT"

run_e4_case() {
    local label="$1"
    local method="$2"
    local bsize="$3"
    local tag="$4"
    local dst="$TMPDIR_EXP/dst_${tag}.bin"

    echo "     Running: $label (3 runs)..."
    local cmd="mycat_bench -m $method -b $bsize $SRC20 $dst"

    read -r r1 u1 s1 <<< "$(measure_minishell_cmd "$cmd" "$TMPDIR_EXP")"
    read -r r2 u2 s2 <<< "$(measure_minishell_cmd "$cmd" "$TMPDIR_EXP")"
    read -r r3 u3 s3 <<< "$(measure_minishell_cmd "$cmd" "$TMPDIR_EXP")"

    local verify="FAIL"
    if cmp -s "$SRC20" "$dst"; then
        verify="PASS"
    fi
    rm -f "$dst"

    local rm um sm
    rm="$(calc_mean3 "$r1" "$r2" "$r3")"
    um="$(calc_mean3 "$u1" "$u2" "$u3")"
    sm="$(calc_mean3 "$s1" "$s2" "$s3")"

    printf "%-24s | %7s | %7s | %7s | %8s | %8s | %8s | %s\n" \
        "$label" "$r1" "$r2" "$r3" "$rm" "$um" "$sm" "$verify" >> "$OUT_REPORT"
}

run_e4_case "read/write - 1 byte"   "sys_byte"   1     "sys_1b"
run_e4_case "read/write - 128 B"    "sys_buf"    128   "sys_128"
run_e4_case "read/write - 1 KiB"    "sys_buf"    1024  "sys_1k"
run_e4_case "read/write - 8 KiB"    "sys_buf"    8192  "sys_8k"
run_e4_case "read/write - 64 KiB"   "sys_buf"    65536 "sys_64k"
run_e4_case "fgetc/fputc - char"    "stdio_char" 1     "stdio_c"
run_e4_case "fread/fwrite - 128 B"  "stdio_buf"  128   "stdio_128"
run_e4_case "fread/fwrite - 1 KiB"  "stdio_buf"  1024  "stdio_1k"
run_e4_case "fread/fwrite - 8 KiB"  "stdio_buf"  8192  "stdio_8k"
run_e4_case "fread/fwrite - 64 KiB" "stdio_buf"  65536 "stdio_64k"

echo "" >> "$OUT_REPORT"
echo "Done! All experimental results saved to: $OUT_REPORT"
