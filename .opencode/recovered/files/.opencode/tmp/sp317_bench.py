#!/usr/bin/env python3
# SP317: performance benchmark verification -- run the 6 bench tests and
# capture their output (timing-sensitive; just verify they run and pass).
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
r = subprocess.run(['cmake', '--build', 'build/wsl-release-native'],
                   capture_output=True, text=True, timeout=590, cwd=ROOT)
if r.returncode != 0:
    print('BUILD FAILED')
    print((r.stdout + r.stderr)[-800:])
    raise SystemExit(1)
print('build rc=0')

r2 = subprocess.run(['ctest', '--test-dir', 'build/wsl-release-native',
                     '--output-on-failure', '-R', 'easy_api|block_bulk|bench_smoke|bench_basis|bench_modes_legs|bench_digests_legs'],
                    capture_output=True, text=True, timeout=590, cwd=ROOT)
print('bench ctest rc=%d' % r2.returncode)
tail = (r2.stdout + r2.stderr).strip().splitlines()
for line in tail[-6:]:
    print('  ' + line[:110])

