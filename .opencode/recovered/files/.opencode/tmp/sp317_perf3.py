#!/usr/bin/env python3
# SP317: find the report that assert-floor-headroom expects.
import io, os, subprocess, glob

ROOT = '/mnt/f/AEAD'
# look for a report with "floor" or "rows"
for pat in ['build/**/*floor*', 'build/**/*headroom*', 'build/**/*report*']:
    for p in glob.glob(os.path.join(ROOT, pat), recursive=True):
        if os.path.isfile(p) and p.endswith('.md'):
            s = io.open(p, encoding='utf-8', errors='replace').read()
            if 'floor' in s.lower() or 'headroom' in s.lower():
                print('=== %s ===' % os.path.relpath(p, ROOT))
                r = subprocess.run(['python3', os.path.join(ROOT, 'scripts/assert-floor-headroom.py'), p],
                                   capture_output=True, text=True, timeout=240, cwd=ROOT)
                print('  rc=%d' % r.returncode)
                print('  ' + (r.stdout + r.stderr).strip().splitlines()[-1][:110])

