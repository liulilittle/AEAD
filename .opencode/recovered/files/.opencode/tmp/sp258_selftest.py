#!/usr/bin/env python3
# SP258: selftest for the --reps x --lengths combined work limit.
#
# The individual caps (SP257) are not enough: `--reps 10000 --lengths 4 MiB`
# passes both yet exceeds two minutes.  This selftest pins the product bound.
import os, subprocess, sys

ROOT = '/mnt/f/AEAD'
EXE = os.path.join(ROOT, 'build/wsl-release-native/bench/aead_perf_bench')

assert os.path.isfile(EXE), 'aead_perf_bench not built'

OVER_WORK = [
    (['--reps', '10000', '--lengths', '4194304'], 'work limit'),
    (['--reps', '10000', '--lengths', '1048576'], 'work limit'),
    (['--reps', '1000', '--lengths', '4194304'], 'work limit'),
]

LEGAL = [
    (['--reps', '9', '--lengths',
      '0,1,15,16,17,63,64,65,127,128,129,1000,4096,8192,65536,1048576'], 90),
    (['--reps', '10000', '--lengths', '64'], 60),
    (['--reps', '3', '--lengths', '4194304'], 120),
]


def run(opts, timeout=60):
    r = subprocess.run([EXE, 'modes'] + opts + ['--no-openssl', '--no-soft'],
                       capture_output=True, text=True, timeout=timeout)
    return r.returncode, r.stdout + r.stderr


print('=== over-work combinations must be rejected quickly ===')
for opts, needle in OVER_WORK:
    try:
        rc, out = run(opts, timeout=20)
    except subprocess.TimeoutExpired:
        raise AssertionError('%s must be rejected, not hang' % opts)
    first = out.strip().splitlines()[0][:60] if out.strip() else ''
    print('  %-44s rc=%-3d %s' % (' '.join(opts), rc, first))
    assert rc == 2, '%s must be rejected: %s' % (opts, out[:80])
    assert needle in out, '%s: error must name the work limit' % opts

print('=== legal combinations must be accepted ===')
for opts, tmo in LEGAL:
    rc, out = run(opts, timeout=tmo)
    print('  %-44s rc=%-3d' % (' '.join(opts)[:42], rc))
    assert rc == 0, '%s must be accepted: %s' % (opts, out[:80])

print()
print('SELFTEST: PASS')

