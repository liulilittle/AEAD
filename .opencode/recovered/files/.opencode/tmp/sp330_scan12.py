#!/usr/bin/env python3
# SP330: targeted search for verify_kats references (no full walk).
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
paths = []
for pat in ['tests/oracle/*', 'tests/CMakeLists.txt', 'scripts/*.sh',
            'CMakeLists.txt', 'docs/*.md']:
    paths.extend(glob.glob(os.path.join(ROOT, pat)))
for p in sorted(set(paths)):
    try:
        s = io.open(p, encoding='utf-8', errors='replace').read()
    except Exception:
        continue
    if 'verify_kats' in s or 'check_kat_coverage' in s:
        print('  ' + os.path.relpath(p, ROOT))
        for m in re.finditer(r'.*(verify_kats|check_kat_coverage).*', s):
            print('      ' + m.group(0).strip()[:100])

