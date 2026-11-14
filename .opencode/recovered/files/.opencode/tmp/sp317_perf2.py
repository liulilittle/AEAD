#!/usr/bin/env python3
# SP317: run assert-floor-headroom with the perf report.
import io, os, subprocess, glob

ROOT = '/mnt/f/AEAD'
# find a perf report
reports = glob.glob(os.path.join(ROOT, 'build/**/*PERF*'), recursive=True) + \
          glob.glob(os.path.join(ROOT, 'build/**/*perf*'), recursive=True) + \
          glob.glob(os.path.join(ROOT, 'docs/**/*perf*'), recursive=True)
print('reports: %d' % len(reports))
for r in reports[:5]:
    print('  ' + os.path.relpath(r, ROOT))
if reports:
    r = subprocess.run(['python3', os.path.join(ROOT, 'scripts/assert-floor-headroom.py'),
                        reports[0]], capture_output=True, text=True, timeout=240, cwd=ROOT)
    print('=== assert-floor-headroom rc=%d ===' % r.returncode)
    print((r.stdout + r.stderr).strip().splitlines()[-8:])

