#!/usr/bin/env python3
# SP275: probe the Usage-declaration blind spot.
# check-doc-args.py checks documented invocations, but does it check that a
# script's own `Usage:` line declares only real arguments?
import io, os, re, subprocess, tempfile, shutil

ROOT = '/mnt/f/AEAD'
G = os.path.join(ROOT, 'scripts/check-doc-args.py')
txt = io.open(G, encoding='utf-8', newline='').read()

fix = tempfile.mkdtemp(prefix='sp275b-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'docs'))
os.makedirs(os.path.join(fix, 'scripts'))

# Script declares --keep in Usage but never parses it; no doc invocation.
io.open(os.path.join(fix, 'scripts', 'phantom.sh'), 'w').write(
    '#!/usr/bin/env bash\n# Usage: phantom.sh [--keep]\necho hi\n')
io.open(os.path.join(fix, 'README.md'), 'w', encoding='utf-8').write('# no invocations\n')

mut = txt.replace("ROOT = '/mnt/f/AEAD'", "ROOT = %r" % fix)
assert mut != txt
tmp = os.path.join(fix, 'gate.py')
io.open(tmp, 'w', encoding='utf-8', newline='').write(mut)

r = subprocess.run(['python3', tmp], capture_output=True, text=True, timeout=60)
print('=== phantom --keep declared in Usage, never parsed ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().replace('\n', '\n          '))

shutil.rmtree(fix)

