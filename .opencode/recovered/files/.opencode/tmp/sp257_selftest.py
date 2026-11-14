#!/usr/bin/env python3
# SP257: selftest for the --reps / --warmup / --lengths upper bounds.
#
# A hang is a failure: every over-limit value must exit 2 quickly, and the
# at-limit values must be ACCEPTED (not rejected) -- the bound is a ceiling on
# work, not a claim that the value is unusable.
import os, subprocess, sys

ROOT = '/mnt/f/AEAD'
EXE = os.path.join(ROOT, 'build/wsl-release-native/bench/aead_perf_bench')

assert os.path.isfile(EXE), 'aead_perf_bench not built'

OVER = [
    (['--reps', '100001'], '--reps'),
    (['--reps', '100000000'], '--reps'),
    (['--warmup', '60001'], '--warmup'),
    (['--lengths', '67108865'], '--lengths'),
    (['--lengths', '1073741824'], '--lengths'),
]

# At-limit values must be ACCEPTED.  Keep the work small so the run is fast.
AT_LIMIT = [
    ['--reps', '100000', '--lengths', '64'],
    ['--warmup', '60000', '--lengths', '64'],
]


def run(opts, timeout=60):
    r = subprocess.run([EXE, 'modes'] + opts + ['--no-openssl', '--no-soft'],
                       capture_output=True, text=True, timeout=timeout)
    return r.returncode, r.stdout + r.stderr


print('=== over-limit values must be rejected quickly ===')
for opts, flag in OVER:
    try:
        rc, out = run(opts, timeout=20)
    except subprocess.TimeoutExpired:
        raise AssertionError('%s must be rejected, not hang' % opts)
    first = out.strip().splitlines()[0][:60] if out.strip() else ''
    print('  %-32s rc=%-3d %s' % (' '.join(opts), rc, first))
    assert rc == 2, '%s must be rejected: %s' % (opts, out[:80])
    assert flag in out, '%s: error must name the flag' % opts

print('=== at-limit values must be accepted ===')
for opts in AT_LIMIT:
    rc, out = run(opts, timeout=60)
    print('  %-32s rc=%-3d' % (' '.join(opts), rc))
    assert rc == 0, '%s must be accepted: %s' % (opts, out[:80])

print()
print('SELFTEST: PASS')

