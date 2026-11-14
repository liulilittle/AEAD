#!/usr/bin/env python3
# SP256: what does --reps actually do?  Compare the reported median count.
import os, re, subprocess

ROOT = '/mnt/f/AEAD'
BUILD = os.path.join(ROOT, 'build/wsl-release-native')
exe = os.path.join(BUILD, 'tests/x86/bench_x86')

for args in [['--lengths', '64'],
             ['--reps', '3', '--lengths', '64'],
             ['--reps', '50', '--lengths', '64'],
             ['--reps', 'notanumber', '--lengths', '64'],
             ['--reps', '0', '--lengths', '64'],
             ['--reps', '65536x', '--lengths', '64']]:
    r = subprocess.run([exe] + args, capture_output=True, text=True, timeout=60)
    first = (r.stdout + r.stderr).strip().splitlines()[0] if (r.stdout + r.stderr).strip() else ''
    print('  %-38s rc=%d  %s' % (' '.join(args), r.returncode, first[:70]))

