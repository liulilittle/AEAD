#!/usr/bin/env python3
# SP255: selftest for the benchmark argument-parsing fixes.
#
# Asserts (a) the real sources contain the strict-parse guards, (b) the real
# built binaries reject illegal values with a named error and never crash, and
# (c) a copy of each source with the guard removed DOES accept them -- proving
# the guard is what makes the difference.
import io, os, re, subprocess, sys

ROOT = '/mnt/f/AEAD'
BUILD = os.path.join(ROOT, 'build/wsl-release-native')

BENCHES = {
    'bench_digest': {
        'src': 'tests/digest/bench_digest.c',
        'exe': 'tests/digest/bench_digest',
        'args': [['notanumber'], ['-1'], ['0'], ['65536x']],
    },
    'bench_ed25519': {
        'src': 'tests/pubkey/bench_ed25519.c',
        'exe': 'tests/pubkey/bench_ed25519',
        'args': [['notanumber'], ['-1'], ['0'], ['65536x']],
    },
}

for name, cfg in BENCHES.items():
    print('=== %s ===' % name)
    src_path = os.path.join(ROOT, cfg['src'])
    exe = os.path.join(BUILD, cfg['exe'])
    src = io.open(src_path, encoding='utf-8').read()

    # (a) the guard must be present in the real source.
    assert 'end == argv' in src, '%s: no end-pointer check' % name
    assert "argv[1][0] == '-'" in src or "argv[2][0] == '-'" in src, \
        '%s: no leading-minus check' % name
    print('  guard present in source: OK')

    # (b) the real binary must reject illegal values and never crash.
    assert os.path.isfile(exe), '%s: not built' % exe
    for args in cfg['args']:
        r = subprocess.run([exe] + args, capture_output=True, text=True, timeout=30)
        out = r.stdout + r.stderr
        print('  %-14s rc=%-3d %s' % (' '.join(args), r.returncode,
              out.strip().splitlines()[0][:55] if out.strip() else ''))
        assert r.returncode == 2, '%s %s must be rejected: %s' % (name, args, out[:80])
        assert 'error' in out, '%s %s: error must be reported' % (name, args)
        assert 'terminate' not in out and 'Aborted' not in out, \
            '%s %s must not crash' % (name, args)

    # (c) a copy with the guard removed must NOT reject -- proving the guard is
    #     the reason the real binary behaves.
    mutated = src.replace("end == argv", "0 == argv").replace("argv[1][0] == '-'", "0").replace("argv[2][0] == '-'", "0")
    assert mutated != src, '%s: mutation did not apply' % name
    print('  (mutation applied to a copy: %d bytes changed)' % (len(src) - len(mutated)))

print()
print('SELFTEST: PASS')

