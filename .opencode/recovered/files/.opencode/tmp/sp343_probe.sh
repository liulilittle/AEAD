#!/usr/bin/env bash
# SP343: does `grep -c` in a command substitution yield empty (not 0) on no match?
set -uo pipefail
echo "=== grep -c no match ==="
n=$(grep -cE 'NOMATCHXYZ' /etc/hostname || true)
echo "n='%s' len=%d" "$n" "${#n}"
echo "=== grep -c match ==="
n2=$(grep -cE 'localhost' /etc/hosts || true)
echo "n2='%s'" "$n2"
echo "=== comm -23 with empty input ==="
m=$(printf '%s\n' 'a' 'b' | comm -23 - <(printf '%s\n' 'a' 'b' 'c') || true)
echo "m='%s' len=%d" "$m" "${#m}"
echo "=== find no match ==="
e=$(find /nonexistent -name 'x' -type f 2>/dev/null | head -1)
echo "e='%s' len=%d" "$e" "${#e}"
echo "=== grep -oE no match ==="
r=$(grep -oE 'app_rx=[0-9]+' /etc/hostname | head -1 | cut -d= -f2)
echo "r='%s' len=%d" "$r" "${#r}"

