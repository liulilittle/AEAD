#!/usr/bin/env python3
# SP256: quantify what --reps does in aead_perf_bench.
import os, subprocess

ROOT = '/mnt/f/AEAD'
exe = os.path.join(ROOT, 'build/wsl-release-native/bench/aead_perf_bench')

for args in [['modes', '--help'],
             ['modes', '--reps', '3', '--lengths', '64', '--no-openssl'],
             ['modes', '--reps', '9', '--lengths', '64', '--no-openssl'],
             ['modes', '--reps', 'notanumber', '--lengths', '64', '--no-openssl'],
             ['modes', '--reps', '0', '--lengths', '64', '--no-openssl'],
             ['modes', '--reps', '65536x', '--lengths', '64', '--no-openssl']]:
    try:
        r = subprocess.run([exe] + args, capture_output=True, text=True, timeout=25)
        out = (r.stdout + r.stderr).strip().splitlines()
        print('  %-46s rc=%-4d %s' % (' '.join(args), r.returncode,
              out[0][:60] if out else ''))
    except subprocess.TimeoutExpired:
        print('  %-46s TIMEOUT' % ' '.join(args))

