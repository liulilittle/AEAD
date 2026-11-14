#!/usr/bin/env bash
set -u
ROOT=/mnt/f/AEAD
cd "$ROOT" || exit 1
LOG="$ROOT/build/sp252-final.log"
: > "$LOG"

echo "=== value gate ===" >> "$LOG"
python3 scripts/check-doc-values.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== selftest ===" >> "$LOG"
python3 .opencode/tmp/sp252_selftest.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== build-wsl.sh --jobs guard ===" >> "$LOG"
bash -n scripts/build-wsl.sh && echo "  syntax OK" >> "$LOG"
bash scripts/build-wsl.sh release native --jobs notanumber >> "$LOG" 2>&1
echo "  notanumber rc=$?" >> "$LOG"
bash scripts/build-wsl.sh release native --jobs 0 >> "$LOG" 2>&1
echo "  zero rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== arg gate still passes ===" >> "$LOG"
python3 scripts/check-doc-args.py >> "$LOG" 2>&1
echo "  rc=$?" >> "$LOG"

echo >> "$LOG"
echo "=== all documented values ===" >> "$LOG"
python3 - <<'PYEOF' >> "$LOG" 2>&1
import io, os, re
ROOT = '/mnt/f/AEAD'
def strip_comments(t):
    return re.sub(r'^\s*#.*$', '', t, flags=re.M)
seen = set()
for path in [os.path.join(ROOT, 'README.md')] + [
        os.path.join(ROOT, 'docs', f) for f in sorted(os.listdir(os.path.join(ROOT, 'docs')))
        if f.endswith('.md')]:
    txt = strip_comments(io.open(path, encoding='utf-8', errors='replace').read())
    for m in re.finditer(r'\b(?:bash|\./)\s*(scripts/[A-Za-z0-9_.-]+\.sh)((?:[ \t]+[^\s#`]+)*)', txt):
        key = (m.group(1), m.group(2))
        if key in seen:
            continue
        seen.add(key)
        print('  %-38s %s' % (m.group(1), m.group(2).strip() or '(no args)'))
PYEOF

cat "$LOG"

