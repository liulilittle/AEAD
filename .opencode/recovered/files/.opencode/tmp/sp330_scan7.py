#!/usr/bin/env python3
# SP330: is check_kat_coverage.sh part of the gate set / build-all?
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
print('=== references to check_kat_coverage ===')
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'scripts')):
    for f in filenames:
        p = os.path.join(dirpath, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        if 'check_kat_coverage' in s:
            print('  ' + os.path.relpath(p, ROOT))
print()
print('=== is camellia tested elsewhere? ===')
for p in glob.glob(os.path.join(ROOT, 'tests/**/*camellia*'), recursive=True):
    print('  ' + os.path.relpath(p, ROOT))
print()
print('=== camellia in verify_kats.c? ===')
p = os.path.join(ROOT, 'tests/oracle/verify_kats.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
for m in re.finditer(r'.*[Cc]amellia.*', s):
    print('  ' + m.group(0).strip()[:100])

