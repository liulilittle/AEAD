#!/usr/bin/env python3
# SP256: test the benches that actually call bench_parse_opts.
import os, subprocess

ROOT = '/mnt/f/AEAD'
BUILD = os.path.join(ROOT, 'build/wsl-release-native')

# aead_perf_bench is the multi-suite binary built from bench/*.c
cands = []
for dirpath, dirnames, filenames in os.walk(BUILD):
    dirnames[:] = [d for d in dirnames if d != 'CMakeFiles']
    for f in filenames:
        if f == 'aead_perf_bench':
            cands.append(os.path.join(dirpath, f))

print('=== aead_perf_bench binaries: %d ===' % len(cands))
for exe in cands:
    print('  ' + os.path.relpath(exe, ROOT))

if not cands:
    raise SystemExit(0)

exe = cands[0]
print()
print('=== %s ===' % os.path.relpath(exe, ROOT))
for args in [['modes', '--help'],
             ['modes', '--lengths', '64'],
             ['modes', '--reps', '3', '--lengths', '64'],
             ['modes', '--reps', '50', '--lengths', '64'],
             ['modes', '--reps', 'notanumber', '--lengths', '64'],
             ['modes', '--reps', '0', '--lengths', '64'],
             ['modes', '--reps', '65536x', '--lengths', '64'],
             ['modes', '--warmup', 'notanumber', '--lengths', '64'],
             ['modes', '--lengths', '64x,128']]:
    try:
        r = subprocess.run([exe] + args, capture_output=True, text=True, timeout=30)
        out = (r.stdout + r.stderr).strip().splitlines()
        print('  %-40s rc=%-4d %s' % (' '.join(args), r.returncode,
              out[0][:58] if out else ''))
    except subprocess.TimeoutExpired:
        print('  %-40s TIMEOUT' % ' '.join(args))

