#!/usr/bin/env python3
# SP276: probe check-doc-values.py blind spots.
# Focus: does the dispatcher regex miss the ${1:-} and while-loop forms,
# and does an empty validator set silently pass (like D-571)?
import io, os, re, subprocess, tempfile, shutil

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-values.py')
txt = io.open(G, encoding='utf-8', newline='').read()

fix = tempfile.mkdtemp(prefix='sp276-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'docs'))
os.makedirs(os.path.join(fix, 'scripts'))

# Script A: ${1:-} dispatcher with a value validation for --mode.
io.open(os.path.join(fix, 'scripts', 'dollarbrace.sh'), 'w').write(
    '#!/usr/bin/env bash\n# Usage: scripts/dollarbrace.sh [--mode X]\n'
    'case "${1:-}" in\n'
    '  --mode) shift; MODE="${1:-}" ;;\n'
    '  "") ;;\n'
    '  *) echo "error: unknown" >&2; exit 2 ;;\n'
    'esac\n'
    'case "${MODE}" in gcc|clang) ;; *) echo "bad mode" >&2; exit 2 ;; esac\n')
# Script B: while-loop dispatcher with a value validation.
io.open(os.path.join(fix, 'scripts', 'whileloop.sh'), 'w').write(
    '#!/usr/bin/env bash\n# Usage: scripts/whileloop.sh [--mode X]\n'
    'while [ $# -gt 0 ]; do\n'
    '  case "$1" in\n'
    '    --mode) shift; MODE="${1:-}" ;;\n'
    '    *) echo "error: unknown" >&2; exit 2 ;;\n'
    '  esac\n'
    '  shift\n'
    'done\n'
    'case "${MODE}" in gcc|clang) ;; *) echo "bad mode" >&2; exit 2 ;; esac\n')
# Script C: no dispatcher at all.
io.open(os.path.join(fix, 'scripts', 'nodisp.sh'), 'w').write(
    '#!/usr/bin/env bash\n# Usage: scripts/nodisp.sh [--mode X]\necho hi\n')

# Documented invocations with an ILLEGAL value (bogus mode).
for s in ('dollarbrace', 'whileloop', 'nodisp'):
    io.open(os.path.join(fix, 'README.md'), 'a', encoding='utf-8').write(
        'bash scripts/%s.sh --mode bogus\n' % s)

mut = txt.replace("ROOT = '/mnt/f/AEAD'", "ROOT = %r" % fix)
assert mut != txt
tmp = os.path.join(fix, 'gate.py')
io.open(tmp, 'w', encoding='utf-8', newline='').write(mut)

r = subprocess.run(['python3', tmp], capture_output=True, text=True, timeout=60)
print('=== documented --mode bogus against three script forms ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().replace('\n', '\n          '))

# Control: a LEGAL value.
io.open(os.path.join(fix, 'README.md'), 'w', encoding='utf-8').write(
    'bash scripts/dollarbrace.sh --mode gcc\n'
    'bash scripts/whileloop.sh --mode clang\n')
r = subprocess.run(['python3', tmp], capture_output=True, text=True, timeout=60)
print('=== documented --mode gcc/clang (legal) ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().replace('\n', '\n          '))

shutil.rmtree(fix)

