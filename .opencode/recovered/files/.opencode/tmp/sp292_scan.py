#!/usr/bin/env python3
# SP292: check-doc-args.py blind spots:
#  (1) usage_declared_args() only reads the FIRST `Usage:` line -- a Usage
#      block whose flags are on continuation lines is missed;
#  (2) documented_invocations() matches `bash scripts/x.sh` but not
#      `sh scripts/x.sh` or `source scripts/x.sh`;
#  (3) dispatcher() requires `case "${1:-}"` or `case "$1"` -- a
#      `case $1 in` (unquoted) is missed.
import io, os, re
ROOT = '/mnt/f/AEAD'
SCRIPTS = os.path.join(ROOT, 'scripts')
# (3) unquoted $1 dispatchers
unquoted = []
for fn in sorted(os.listdir(SCRIPTS)):
    if not fn.endswith('.sh'):
        continue
    txt = io.open(os.path.join(SCRIPTS, fn), encoding='utf-8', errors='replace').read()
    if re.search(r'case\s+\$1\s+in', txt):
        unquoted.append(fn)
print('=== scripts with unquoted case $1 in: %d ===' % len(unquoted))
for fn in unquoted[:10]:
    print('  ' + fn)

# (1) Usage blocks with flags on continuation lines
print()
multi = []
for fn in sorted(os.listdir(SCRIPTS)):
    if not fn.endswith('.sh'):
        continue
    txt = io.open(os.path.join(SCRIPTS, fn), encoding='utf-8', errors='replace').read()
    m = re.search(r'^#\s*Usage:\s*.*$', txt, re.M)
    if not m:
        continue
    # the next line
    lines = txt.splitlines()
    idx = None
    for i, line in enumerate(lines):
        if re.match(r'^#\s*Usage:', line):
            idx = i
            break
    if idx is not None and idx + 1 < len(lines):
        nxt = lines[idx + 1]
        if '--' in nxt:
            multi.append((fn, nxt.strip()[:60]))
print('=== Usage blocks with flags on continuation lines: %d ===' % len(multi))
for fn, s in multi[:10]:
    print('  %-30s %s' % (fn, s))

