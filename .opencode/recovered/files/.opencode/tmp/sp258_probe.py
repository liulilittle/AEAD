#!/usr/bin/env python3
# SP258: measure the worst LEGAL combination of --reps x --lengths.
import os, subprocess, time

ROOT = '/mnt/f/AEAD'
EXE = os.path.join(ROOT, 'build/wsl-release-native/bench/aead_perf_bench')

# Each case is (reps, lengths, timeout)
cases = [
    (9, '0,1,15,16,17,63,64,65,127,128,129,1000,4096,8192,65536,1048576', 60),  # defaults
    (10000, '64', 60),
    (3, '4194304', 120),
    (10000, '4194304', 120),
    (1000, '4194304', 120),
    (100, '4194304', 120),
    (10000, '65536', 60),
    (10000, '1048576', 60),
]

for reps, lengths, tmo in cases:
    args = ['modes', '--reps', str(reps), '--lengths', lengths,
            '--no-openssl', '--no-soft']
    t0 = time.time()
    try:
        r = subprocess.run([EXE] + args, capture_output=True, text=True, timeout=tmo)
        print('  reps=%-6d len=%-30s rc=%-4d %6.1fs' % (reps, lengths[:28], r.returncode, time.time() - t0))
    except subprocess.TimeoutExpired:
        print('  reps=%-6d len=%-30s TIMEOUT >%ds' % (reps, lengths[:28], tmo))

