#!/usr/bin/env python3
# SP319: run perf-floor-gate for the remaining primitives.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
prims = ['poly1305', 'sha-512', 'sha3-256', 'sha3-512', 'blake2b']
r = subprocess.run(['bash', os.path.join(ROOT, 'scripts/perf-floor-gate.sh'),
                    '--build-dir', 'build/wsl-release-native', '--suites', 'core',
                    '--primitives', ','.join(prims), '--allow-known-gap'],
                   capture_output=True, text=True, timeout=590, cwd=ROOT)
print('perf-floor-gate rc=%d' % r.returncode)
lines = (r.stdout + r.stderr).strip().splitlines()
for line in lines[-16:]:
    print('  ' + line[:120])

