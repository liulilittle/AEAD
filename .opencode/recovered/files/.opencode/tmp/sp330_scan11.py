#!/usr/bin/env python3
# SP330: does verify_kats run in ctest?  Is check_kat_coverage orphaned?
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
print('=== verify_kats references ===')
for dirpath, dirnames, filenames in os.walk(ROOT):
    if os.sep + 'build' in dirpath:
        continue
    for f in filenames:
        if not f.endswith(('.c', '.h', '.sh', '.py', '.txt', '.cmake', '.md')):
            continue
        p = os.path.join(dirpath, f)
        if 'verify_kats' in s if False else False:
            pass
        try:
            s = io.open(p, encoding='utf-8', errors='replace').read()
        except Exception:
            continue
        if 'verify_kats' in s:
            print('  ' + os.path.relpath(p, ROOT))
print()
print('=== is verify_kats built/run? ===')
for p in glob.glob(os.path.join(ROOT, 'build*', '**/verify_kats*'), recursive=True):
    print('  ' + os.path.relpath(p, ROOT))

