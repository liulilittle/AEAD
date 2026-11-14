#!/usr/bin/env python3
import io, os
p = '/mnt/f/AEAD/build/sp320-qemu-matrix-full.out'
print('out exists:', os.path.isfile(p))
if os.path.isfile(p):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    lines = s.strip().splitlines()
    print('lines:', len(lines))
    for l in lines[-10:]:
        print('  ' + l[:110])
# is the process alive?
import subprocess
r = subprocess.run(['pgrep', '-f', 'qemu-matrix'], capture_output=True, text=True)
print('qemu-matrix pids:', r.stdout.strip() or '(none)')

