#!/usr/bin/env python3
# SP318: perf-floor-gate for additional primitives.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
r = subprocess.run(['bash', os.path.join(ROOT, 'scripts/perf-floor-gate.sh'),
                    '--build-dir', 'build/wsl-release-native', '--suites', 'core',
                    '--primitives', 'sm4-ctr,aes-ctr'],
                   capture_output=True, text=True, timeout=590, cwd=ROOT)
print('perf-floor-gate rc=%d' % r.returncode)
lines = (r.stdout + r.stderr).strip().splitlines()
for line in lines[-12:]:
    print('  ' + line[:120])

