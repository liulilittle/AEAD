#!/usr/bin/env python3
# SP330: run check_kat_coverage.sh and list KAT vectors.
import io, os, glob, subprocess
ROOT = '/mnt/f/AEAD'
print('=== KAT vector headers ===')
for p in sorted(glob.glob(os.path.join(ROOT, 'tests/vectors/kat_*.h'))):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    cnt = s.count('_COUNT')
    print('  %-40s %d lines, %d COUNT refs' % (os.path.basename(p), s.count('\n') + 1, cnt))
print()
print('=== run check_kat_coverage.sh ===')
r = subprocess.run(['bash', 'tests/oracle/check_kat_coverage.sh'],
                   capture_output=True, text=True, timeout=120, cwd=ROOT)
print('rc=%d' % r.returncode)
print(r.stdout[-600:] if r.stdout else r.stderr[-600:])

