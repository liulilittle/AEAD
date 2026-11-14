#!/usr/bin/env python3
# SP317: find the CURRENT perf-floor report (with the SP182 staleness line).
import io, os, subprocess, glob

ROOT = '/mnt/f/AEAD'
for p in glob.glob(os.path.join(ROOT, 'build/**/*perf*floor*.md'), recursive=True) + \
         glob.glob(os.path.join(ROOT, 'build/**/*floor*.md'), recursive=True):
    if not os.path.isfile(p):
        continue
    s = io.open(p, encoding='utf-8', errors='replace').read()
    if 'staleness' in s.lower() or 'sp182' in s.lower() or 'generated' in s.lower():
        r = subprocess.run(['python3', os.path.join(ROOT, 'scripts/assert-floor-headroom.py'), p],
                           capture_output=True, text=True, timeout=240, cwd=ROOT)
        print('=== %s ===  rc=%d' % (os.path.relpath(p, ROOT), r.returncode))
        print('  ' + (r.stdout + r.stderr).strip().splitlines()[-1][:110])

