#!/usr/bin/env python3
# SP321: run all TLS tests.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
r = subprocess.run(['cmake', '--build', 'build/wsl-release-native'],
                   capture_output=True, text=True, timeout=590, cwd=ROOT)
if r.returncode != 0:
    print('BUILD FAILED'); raise SystemExit(1)
r2 = subprocess.run(['ctest', '--test-dir', 'build/wsl-release-native',
                     '--output-on-failure', '-R', 'tls'],
                    capture_output=True, text=True, timeout=590, cwd=ROOT)
print('TLS ctest rc=%d' % r2.returncode)
lines = (r2.stdout + r2.stderr).strip().splitlines()
for line in lines[-10:]:
    print('  ' + line[:120])

