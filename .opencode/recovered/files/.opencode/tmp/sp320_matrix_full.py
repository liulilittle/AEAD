#!/usr/bin/env python3
# SP320: run the FULL QEMU matrix.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
r = subprocess.run(['bash', os.path.join(ROOT, 'scripts/qemu-matrix.sh'),
                    '--log', 'build/sp320-qemu-matrix-full.log'],
                   capture_output=True, text=True, timeout=590, cwd=ROOT)
print('qemu-matrix rc=%d' % r.returncode)
lines = (r.stdout + r.stderr).strip().splitlines()
for line in lines[-18:]:
    print('  ' + line[:120])

