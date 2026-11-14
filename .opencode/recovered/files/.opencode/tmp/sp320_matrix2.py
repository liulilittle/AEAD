#!/usr/bin/env python3
# SP320: run the full matrix with a longer internal timeout budget.
import io, os, subprocess, time

ROOT = '/mnt/f/AEAD'
log = os.path.join(ROOT, 'build/sp320-qemu-matrix-full.log')
with io.open(log, 'w', encoding='utf-8') as fh:
    p = subprocess.Popen(['bash', os.path.join(ROOT, 'scripts/qemu-matrix.sh'),
                          '--log', 'build/sp320-qemu-matrix-full.log'],
                         stdout=fh, stderr=subprocess.STDOUT, cwd=ROOT)
    try:
        rc = p.wait(timeout=560)
    except subprocess.TimeoutExpired:
        p.kill()
        rc = -9
print('rc=%d' % rc)
if os.path.isfile(log):
    s = io.open(log, encoding='utf-8', errors='replace').read()
    lines = s.strip().splitlines()
    print('lines: %d' % len(lines))
    for l in lines[-12:]:
        print('  ' + l[:110])

