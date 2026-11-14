#!/usr/bin/env python3
# SP325: run X.509 tests and check for TLS linkage.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
r = subprocess.run(['cmake', '--build', 'build/wsl-release-native'],
                   capture_output=True, text=True, timeout=590, cwd=ROOT)
if r.returncode != 0:
    print('BUILD FAILED'); raise SystemExit(1)
r2 = subprocess.run(['ctest', '--test-dir', 'build/wsl-release-native',
                     '--output-on-failure', '-R', 'x509'],
                    capture_output=True, text=True, timeout=590, cwd=ROOT)
print('X.509 ctest rc=%d' % r2.returncode)
lines = (r2.stdout + r2.stderr).strip().splitlines()
for line in lines[-8:]:
    print('  ' + line[:120])

