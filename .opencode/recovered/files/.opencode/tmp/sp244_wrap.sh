#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp244-wrap.log
: > "$LOG"

# Reproduce the wrapper's exact invocation shape against the real tree.
export BUILD=/mnt/f/AEAD/build/wsl-release-native
export ROOT=/mnt/f/AEAD
eval "$(sed -n '/^lasttest_backup() {/,/^}/p' scripts/perf-floor-gate.sh)"
eval "$(sed -n '/^lasttest_restore() {/,/^}/p' scripts/perf-floor-gate.sh)"
eval "$(sed -n '/^run_ctest_preserving() {/,/^}/p' scripts/perf-floor-gate.sh)"

echo "=== wrapper stdout (what AVAILABLE_TESTS would read) ===" >> "$LOG"
out=$(run_ctest_preserving /mnt/f/AEAD/build/sp244-list.log -N | sed -n 's/^ *Test *#[0-9][0-9]*: //p')
echo "  lines: $(printf '%s\n' "$out" | grep -c . )" >> "$LOG"
printf '%s\n' "$out" | head -4 >> "$LOG"

echo >> "$LOG"
echo "=== the log file ===" >> "$LOG"
head -4 build/sp244-list.log >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

