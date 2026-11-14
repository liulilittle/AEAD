#!/usr/bin/env bash
set -u
cd /mnt/f/AEAD || exit 1
LOG=build/sp233-final.log
: > "$LOG"
echo "=== build-deliver ctest" >> "$LOG"
( cd build-deliver && timeout 500 ctest -j16 2>&1 | tail -3 ) >> "$LOG"
echo "=== tree coverage gate" >> "$LOG"
timeout 300 bash scripts/check-tree-coverage.sh 2>&1 | tail -2 >> "$LOG"
echo "=== both TLS gates (default path)" >> "$LOG"
timeout 900 bash scripts/tls-legacy-gate.sh > build/sp233-final-legacy.log 2>&1
echo "  legacy EXIT=$?" >> "$LOG"
timeout 900 bash scripts/sp5-tls-gate.sh > build/sp233-final-sp5.log 2>&1
echo "  sp5 EXIT=$?" >> "$LOG"
echo "=== new generator syntax" >> "$LOG"
for f in scripts/gen_tls10_vectors.py scripts/gen_sp5_tls_vectors.py scripts/gen_legacy_oracle.py scripts/gen_oracle_vectors.py; do
  python3 -c 'import ast,io,sys; ast.parse(io.open(sys.argv[1],encoding="utf-8").read())' "$f" \
    && echo "  OK $f" >> "$LOG" || echo "  FAIL $f" >> "$LOG"
done
echo "=== DONE" >> "$LOG"

