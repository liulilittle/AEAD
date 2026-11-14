#!/usr/bin/env python3
# SP256: test bench_common's --reps / --warmup / --lengths parsing.
import os, subprocess

ROOT = '/mnt/f/AEAD'
BUILD = os.path.join(ROOT, 'build/wsl-release-native')

# find a bench binary that links bench_common
cands = []
for dirpath, dirnames, filenames in os.walk(BUILD):
    dirnames[:] = [d for d in dirnames if d != 'CMakeFiles']
    for f in filenames:
        if f.startswith('bench_') and not f.endswith(('.c', '.cpp', '.o', '.d')):
            p = os.path.join(dirpath, f)
            if os.access(p, os.X_OK):
                cands.append(p)

print('=== candidate bench binaries (%d) ===' % len(cands))
for c in cands[:10]:
    print('  ' + os.path.relpath(c, ROOT))

# Use the first one that accepts --help or --reps
for c in cands:
    rel = os.path.relpath(c, ROOT)
    print()
    print('=== %s ===' % rel)
    for args in [['--reps', 'notanumber'], ['--reps', '0'], ['--reps', '65536x'],
                 ['--warmup', 'notanumber'], ['--warmup', '0'],
                 ['--lengths', '64x,128']]:
        try:
            r = subprocess.run([c] + args, capture_output=True, text=True, timeout=15)
            out = (r.stdout + r.stderr).strip().splitlines()
            print('  %-22s rc=%-4d %s' % (' '.join(args), r.returncode,
                  out[0][:58] if out else ''))
        except subprocess.TimeoutExpired:
            print('  %-22s TIMEOUT' % ' '.join(args))
    break

