#!/usr/bin/env python3
# SP255: locate the built benchmark binaries and test their argument parsing.
import os, subprocess

ROOT = '/mnt/f/AEAD'
BUILD = os.path.join(ROOT, 'build/wsl-release-native')

targets = [
    'tests/digest/bench_digest',
    'tests/pubkey/bench_ed25519',
    'tests/cxx/bench_cxx_overhead',
]

for t in targets:
    exe = os.path.join(BUILD, t)
    print('=== %s ===' % t)
    print('  exists: %s' % os.path.isfile(exe))
    if not os.path.isfile(exe):
        continue
    for args in [['notanumber'], ['-1'], ['0'], ['65536x']]:
        try:
            r = subprocess.run([exe] + args, capture_output=True, text=True, timeout=20)
            first = (r.stdout + r.stderr).strip().splitlines()
            print('  %-14s rc=%-4d %s' % (' '.join(args), r.returncode,
                  first[0][:60] if first else ''))
        except subprocess.TimeoutExpired:
            print('  %-14s TIMEOUT' % ' '.join(args))
    print()

