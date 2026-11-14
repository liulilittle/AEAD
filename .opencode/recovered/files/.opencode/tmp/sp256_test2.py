#!/usr/bin/env python3
# SP256: test bench_common's --reps / --warmup / --lengths on a bench that uses it.
import os, subprocess

ROOT = '/mnt/f/AEAD'
BUILD = os.path.join(ROOT, 'build/wsl-release-native')

cands = [
    'tests/x86/bench_x86',
    'tests/pq/bench_mldsa',
    'tests/pq/bench_mlkem',
    'tests/pq/bench_pq_keccak',
    'tests/pq/bench_slhdsa',
    'tests/digest/bench_sm3_batch',
]

for rel in cands:
    exe = os.path.join(BUILD, rel)
    if not os.path.isfile(exe):
        print('=== %s: NOT BUILT ===' % rel)
        continue
    print('=== %s ===' % rel)
    for args in [['--help'], ['--reps', 'notanumber', '--lengths', '64'],
                 ['--reps', '0', '--lengths', '64'],
                 ['--reps', '65536x', '--lengths', '64'],
                 ['--warmup', 'notanumber', '--lengths', '64'],
                 ['--warmup', '0', '--lengths', '64'],
                 ['--lengths', '64x,128']]:
        try:
            r = subprocess.run([exe] + args, capture_output=True, text=True, timeout=20)
            out = (r.stdout + r.stderr).strip().splitlines()
            print('  %-30s rc=%-4d %s' % (' '.join(args), r.returncode,
                  out[0][:56] if out else ''))
        except subprocess.TimeoutExpired:
            print('  %-30s TIMEOUT' % ' '.join(args))
    print()

