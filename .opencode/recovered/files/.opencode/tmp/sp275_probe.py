#!/usr/bin/env python3
# SP275: probe check-doc-args.py blind spots.
import io, os, re, subprocess, tempfile, shutil

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-args.py')
txt = io.open(G, encoding='utf-8', newline='').read()

fix = tempfile.mkdtemp(prefix='sp275-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'docs'))
os.makedirs(os.path.join(fix, 'scripts'))

# A script with NO case dispatcher but a documented argument.
io.open(os.path.join(fix, 'scripts', 'nodisp.sh'), 'w').write(
    '#!/usr/bin/env bash\n# Usage: nodisp.sh [--keep]\necho hi\n')
io.open(os.path.join(fix, 'README.md'), 'w', encoding='utf-8').write(
    'bash scripts/nodisp.sh --keep\n')

mut = txt.replace("ROOT = '/mnt/f/AEAD'", "ROOT = %r" % fix)
assert mut != txt
tmp = os.path.join(fix, 'gate.py')
io.open(tmp, 'w', encoding='utf-8', newline='').write(mut)

r = subprocess.run(['python3', tmp], capture_output=True, text=True, timeout=60)
print('=== no-dispatcher script, documented --keep ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().replace('\n', '\n          '))

# Control: same script WITH a dispatcher accepting --keep.
io.open(os.path.join(fix, 'scripts', 'nodisp.sh'), 'w').write(
    '#!/usr/bin/env bash\n# Usage: nodisp.sh [--keep]\ncase "$1" in\n  --keep) ;;\n  *) echo "error: unknown" >&2; exit 2 ;;\nesac\necho hi\n')
r = subprocess.run(['python3', tmp], capture_output=True, text=True, timeout=60)
print('=== with dispatcher, --keep accepted ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().replace('\n', '\n          '))

shutil.rmtree(fix)

