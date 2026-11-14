#!/usr/bin/env python3
# SP275: probe the Usage-declaration blind spot with the fixed dispatcher.
# A script whose Usage declares --keep but whose dispatcher rejects it must FAIL.
import io, os, re, subprocess, tempfile, shutil

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-args.py')
txt = io.open(G, encoding='utf-8', newline='').read()

fix = tempfile.mkdtemp(prefix='sp275c-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'docs'))
os.makedirs(os.path.join(fix, 'scripts'))

# Usage declares --keep, dispatcher rejects it.
io.open(os.path.join(fix, 'scripts', 'phantom.sh'), 'w').write(
    '#!/usr/bin/env bash\n# Usage: scripts/phantom.sh [--keep]\n'
    'case "$1" in\n  *) echo "error: unknown" >&2; exit 2 ;;\nesac\necho hi\n')
io.open(os.path.join(fix, 'README.md'), 'w', encoding='utf-8').write('# no invocations\n')

mut = txt.replace("ROOT = '/mnt/f/AEAD'", "ROOT = %r" % fix)
assert mut != txt
tmp = os.path.join(fix, 'gate.py')
io.open(tmp, 'w', encoding='utf-8', newline='').write(mut)

r = subprocess.run(['python3', tmp], capture_output=True, text=True, timeout=60)
print('=== Usage declares --keep, dispatcher rejects it ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().replace('\n', '\n          '))

shutil.rmtree(fix)

