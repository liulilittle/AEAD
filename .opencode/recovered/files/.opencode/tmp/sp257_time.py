#!/usr/bin/env python3
# SP257: how long do the at-cap values actually take?
import os, subprocess, time

ROOT = '/mnt/f/AEAD'
EXE = os.path.join(ROOT, 'build/wsl-release-native/bench/aead_perf_bench')

for label, args in [
    ('--reps 100000 --lengths 64', ['modes', '--reps', '100000', '--lengths', '64', '--no-openssl', '--no-soft']),
    ('--reps 10000 --lengths 64', ['modes', '--reps', '10000', '--lengths', '64', '--no-openssl', '--no-soft']),
    ('--reps 1000 --lengths 64', ['modes', '--reps', '1000', '--lengths', '64', '--no-openssl', '--no-soft']),
    ('--lengths 1048576 --reps 3', ['modes', '--reps', '3', '--lengths', '1048576', '--no-openssl', '--no-soft']),
]:
    t0 = time.time()
    try:
        r = subprocess.run([EXE] + args, capture_output=True, text=True, timeout=120)
        print('  %-34s rc=%-4d %6.1fs' % (label, r.returncode, time.time() - t0))
    except subprocess.TimeoutExpired:
        print('  %-34s TIMEOUT >120s' % label)

