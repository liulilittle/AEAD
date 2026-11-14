#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp249-final.log"
: > "$LOG"

echo "=== gate ===" >> "$LOG"
python3 scripts/check-doc-pair-consistency.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== selftest ===" >> "$LOG"
python3 .opencode/tmp/sp248_selftest.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== pair count by directory ===" >> "$LOG"
python3 - <<'PYEOF' >> "$LOG" 2>&1
import os
ROOT = '/mnt/f/AEAD'
for D in ['docs/api', 'docs']:
    p = os.path.join(ROOT, D)
    n = sum(1 for f in os.listdir(p) if f.endswith('.en.md')
            and os.path.isfile(os.path.join(p, f.replace('.en.md', '.zh.md'))))
    print('  %-10s %d pairs' % (D, n))
PYEOF

cat "$LOG"

