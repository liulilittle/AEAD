#!/usr/bin/env python3
# SP328: run the async-usability test suite.
import io, os, subprocess
ROOT = '/mnt/f/AEAD'
r = subprocess.run(['ctest', '--test-dir', 'build/async-usability',
                    '--output-on-failure'],
                   capture_output=True, text=True, timeout=590, cwd=ROOT)
print('async-usability ctest rc=%d' % r.returncode)
lines = (r.stdout + r.stderr).strip().splitlines()
for line in lines[-10:]:
    print('  ' + line[:120])

