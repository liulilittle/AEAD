#!/usr/bin/env bash
# SP343: does `grep -oE | head -1 | cut` lose data when head exits early?
set -uo pipefail
echo "=== multi-match: does head -1 truncate correctly? ==="
r=$(printf 'app_rx=100\napp_rx=200\napp_rx=300\n' | grep -oE 'app_rx=[0-9]+' | head -1 | cut -d= -f2)
echo "r='$r' (expect 100)"
echo "=== no match ==="
r2=$(printf 'nomatch\n' | grep -oE 'app_rx=[0-9]+' | head -1 | cut -d= -f2)
echo "r2='$r2' len=${#r2} (expect empty)"
echo "=== grep -c with || true ==="
n=$(grep -cE 'NOMATCHXYZ' /etc/hostname || true)
echo "n='$n' (expect 0)"

