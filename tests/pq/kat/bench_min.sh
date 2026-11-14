#!/bin/bash
# Run bench_mlkem N times and report the minimum per (parameter set, operation).
# The minimum is the least-contaminated sample on a shared machine.
N="${1:-10}"
BIN="${2:-/mnt/f/AEAD/build/wsl-release-native/tests/pq/bench_mlkem}"
for i in $(seq 1 "$N"); do "$BIN"; done | awk '
    { key = $1 " " $2; v = $3 + 0;
      if (!(key in best) || v < best[key]) best[key] = v }
    END { for (k in best) printf "%s %d\n", k, best[k] }' | sort
