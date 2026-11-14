#!/usr/bin/env python3
# SP320: poll the background matrix run.
import io, os, time
p = '/mnt/f/AEAD/build/sp320-qemu-matrix-full.log'
for _ in range(60):
    if os.path.isfile(p):
        s = io.open(p, encoding='utf-8', errors='replace').read()
        if 'RESULT' in s or 'summary' in s:
            lines = s.strip().splitlines()
            for l in lines[-14:]:
                print('  ' + l[:110])
            break
    time.sleep(10)
else:
    print('still running; last lines:')
    if os.path.isfile(p):
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for l in s.strip().splitlines()[-5:]:
            print('  ' + l[:110])

