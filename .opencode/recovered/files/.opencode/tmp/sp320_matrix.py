#!/usr/bin/env python3
# SP320: run the QEMU matrix (smoke subset first).
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
r = subprocess.run(['bash', os.path.join(ROOT, 'scripts/qemu-matrix.sh'),
                    '--only', 'smoke', '--log', 'build/sp320-qemu-matrix.log'],
                   capture_output=True, text=True, timeout=590, cwd=ROOT)
print('qemu-matrix rc=%d' % r.returncode)
lines = (r.stdout + r.stderr).strip().splitlines()
for line in lines[-14:]:
    print('  ' + line[:120])

