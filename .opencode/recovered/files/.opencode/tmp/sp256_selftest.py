#!/usr/bin/env python3
# SP256: selftest for bench_common's option parsing.
#
# Uses the real aead_perf_bench binary.  The key assertion is BEHAVIOUR: every
# illegal value must exit 2 naming the flag, and every legal value -- including
# --warmup 0 and --lengths 0, which the tests rely on -- must still be accepted.
import os, subprocess, sys

ROOT = '/mnt/f/AEAD'
EXE = os.path.join(ROOT, 'build/wsl-release-native/bench/aead_perf_bench')

assert os.path.isfile(EXE), 'aead_perf_bench not built: %s' % EXE

ILLEGAL = [
    (['--reps', 'notanumber'], '--reps'),
    (['--reps', '0'], '--reps'),
    (['--reps', '-1'], '--reps'),
    (['--reps', '65536x'], '--reps'),
    (['--warmup', 'notanumber'], '--warmup'),
    (['--warmup', '-1'], '--warmup'),
    (['--lengths', '64x,128'], '--lengths'),
    (['--lengths', '-1'], '--lengths'),
    (['--lengths', '64,,128'], '--lengths'),
]

LEGAL = [
    ['--reps', '3'],
    ['--reps', '9'],
    ['--reps', '50'],
    ['--warmup', '0'],      # "no warm-up" -- used by the bench tests
    ['--warmup', '1000'],
    ['--lengths', '0'],     # 0 is a legal length (first default)
    ['--lengths', '64'],
    ['--lengths', '64,128,256'],
]


def run(opts):
    r = subprocess.run([EXE, 'modes'] + opts + ['--no-openssl', '--no-soft'],
                       capture_output=True, text=True, timeout=90)
    return r.returncode, r.stdout + r.stderr


print('=== illegal values ===')
for opts, flag in ILLEGAL:
    rc, out = run(opts)
    first = out.strip().splitlines()[0][:60] if out.strip() else ''
    print('  %-30s rc=%-3d %s' % (' '.join(opts), rc, first))
    assert rc == 2, '%s must be rejected: %s' % (opts, out[:80])
    assert flag in out, '%s: error must name the flag' % opts

print('=== legal values ===')
for opts in LEGAL:
    rc, out = run(opts)
    print('  %-30s rc=%-3d' % (' '.join(opts), rc))
    assert rc == 0, '%s must be accepted: %s' % (opts, out[:80])

print()
print('SELFTEST: PASS')

