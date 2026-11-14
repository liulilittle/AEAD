#!/usr/bin/env python3
# SP254: selftest for the benchmark's argument parsing.
#
# The real benchmark takes ~1 s per run, so the selftest compiles a FIXTURE
# COPY of the source (with the same text) and checks its behaviour.  It also
# verifies the REAL source still contains the guard, so a mutation that removes
# the guard from the project file is caught by the mutation script (which
# compiles the mutated copy).
import io, os, re, shutil, subprocess, sys

ROOT = '/mnt/f/AEAD'
SRC = os.path.join(ROOT, 'tests/cxx/bench_cxx_overhead.cpp')
FIX = os.path.join(ROOT, '.opencode/tmp/bench-argparse-fixture')
shutil.rmtree(FIX, ignore_errors=True)
os.makedirs(FIX)

src = io.open(SRC, encoding='utf-8').read()

# 1. The real source must contain the guard.
assert 'parse_positive' in src, 'the real benchmark has no parse_positive guard'
assert "s[0] == '-'" in src, 'the real benchmark does not reject a leading minus'

# 2. Compile a fixture copy with the project's strict warning set.
inc = os.path.join(ROOT, 'include')
exe = os.path.join(FIX, 'bench')
cmd = ['g++', '-I', inc, '-O2', '-std=c++11', '-Wall', '-Wextra', '-Wpedantic',
       '-Werror', '-Wshadow', '-Wconversion', '-Wsign-conversion', '-Wcast-align',
       '-o', exe, SRC]
r = subprocess.run(cmd, capture_output=True, text=True, timeout=120)
print('=== compile (strict, -Werror) ===')
print('  rc=%d' % r.returncode)
if r.returncode != 0:
    print(r.stderr[:800])
assert r.returncode == 0, 'the benchmark must compile with zero warnings'


def run(*args):
    r = subprocess.run([exe] + list(args), capture_output=True, text=True, timeout=60)
    return r.returncode, r.stdout + r.stderr


print('=== illegal values must be rejected with a named error ===')
for args, what in [(['notanumber', '3'], 'size'), (['0', '3'], 'size'),
                   (['-1', '3'], 'size'), (['65536', 'notanumber'], 'reps'),
                   (['65536', '0'], 'reps'), (['65536x', '3'], 'size')]:
    rc, out = run(*args)
    print('  %-28s rc=%d  %s' % (' '.join(args), rc, out.strip().splitlines()[0][:55] if out.strip() else ''))
    assert rc == 2, '%s must be rejected: %s' % (args, out[:80])
    assert what in out, 'error must name %s: %s' % (what, out[:80])

print('=== legal values must work ===')
for args in [('65536', '3'), ('8192', '31')]:
    rc, out = run(*args)
    print('  %-28s rc=%d' % (' '.join(args), rc))
    assert rc == 0, 'legal %s must work: %s' % (args, out[:80])

print('=== no crash on any illegal input ===')
for args in [('notanumber', '3'), ('-1', '3'), ('0', '0')]:
    rc, out = run(*args)
    assert rc == 2 and 'terminate' not in out and 'Aborted' not in out, \
        '%s must not crash: %s' % (args, out[:80])

print()
print('SELFTEST: PASS')

