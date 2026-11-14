#!/usr/bin/env python3
# SP257: quantify how long large --reps / --lengths values take.
import os, subprocess, time

ROOT = '/mnt/f/AEAD'
EXE = os.path.join(ROOT, 'build/wsl-release-native/bench/aead_perf_bench')

cases = [
    ('--reps', '100', '64'),
    ('--reps', '1000', '64'),
    ('--reps', '100000', '64'),
    ('--reps', '100000000', '64'),
    ('--lengths', '1048576', '3'),
    ('--lengths', '1073741824', '3'),
]

for flag, val, other in cases:
    if flag == '--reps':
        args = ['modes', '--reps', val, '--lengths', other, '--no-openssl', '--no-soft']
        label = '--reps %s' % val
    else:
        args = ['modes', '--reps', other, '--lengths', val, '--no-openssl', '--no-soft']
        label = '--lengths %s' % val
    t0 = time.time()
    try:
        r = subprocess.run([EXE] + args, capture_output=True, text=True, timeout=30)
        dt = time.time() - t0
        first = (r.stdout + r.stderr).strip().splitlines()
        print('  %-22s rc=%-4d %5.1fs  %s' % (label, r.returncode, dt,
              first[0][:50] if first else ''))
    except subprocess.TimeoutExpired:
        dt = time.time() - t0
        print('  %-22s TIMEOUT after %.1fs' % (label, dt))

