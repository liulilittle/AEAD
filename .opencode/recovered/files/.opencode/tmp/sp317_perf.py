#!/usr/bin/env python3
# SP317: run the perf-floor gate (assert-floor-headroom) and report.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
# find the perf-floor gate script and its entry point
for cand in ['scripts/check-floor-model.py', 'scripts/assert-floor-headroom.py']:
    p = os.path.join(ROOT, cand)
    if os.path.isfile(p):
        r = subprocess.run(['python3', p], capture_output=True, text=True,
                           timeout=240, cwd=ROOT)
        print('=== %s ===  rc=%d' % (cand, r.returncode))
        print((r.stdout + r.stderr).strip().splitlines()[-6:])
        print()

