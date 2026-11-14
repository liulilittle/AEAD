#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp243-helper3.log
: > "$LOG"

export OUT=build/perf-floor-gate
LOG_FILE="$OUT/ctest-digest_dispatch.log"

echo "=== raw awk test ===" >> "$LOG"
awk -v key="SHA-512" '
    $1 == "dispatch:" && $2 == key && $3 == "->" { print $4; exit }
' "$LOG_FILE" >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== does the line exist at all? ===" >> "$LOG"
grep -c 'dispatch: SHA-512' "$LOG_FILE" >> "$LOG" 2>&1

echo >> "$LOG"
echo "=== what does awk see? ===" >> "$LOG"
awk '$1 == "dispatch:" && $2 == "SHA-512" { printf "  fields: [%s][%s][%s][%s]\n", $1,$2,$3,$4 }' "$LOG_FILE" | head -3 >> "$LOG"

echo >> "$LOG"
echo "=== is the log line ending CRLF? ===" >> "$LOG"
file "$LOG_FILE" >> "$LOG" 2>&1
grep -m1 'dispatch: SHA-512' "$LOG_FILE" | od -c | tail -3 >> "$LOG"
echo "=== DONE ===" >> "$LOG"
cat "$LOG"

