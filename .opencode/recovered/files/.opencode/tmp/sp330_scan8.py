#!/usr/bin/env python3
# SP330: is kat_camellia.h used anywhere?
import io, os, glob, re
ROOT = '/mnt/f/AEAD'
print('=== references to kat_camellia.h ===')
for dirpath, dirnames, filenames in os.walk(ROOT):
    # skip build trees to reduce noise
    if os.sep + 'build' in dirpath:
        continue
    for f in filenames:
        if not f.endswith(('.c', '.h', '.sh', '.py', '.txt', '.cmake', '.md')):
            continue
        p = os.path.join(dirpath, f)
        try:
            s = io.open(p, encoding='utf-8', errors='replace').read()
        except Exception:
            continue
        if 'kat_camellia' in s:
            print('  ' + os.path.relpath(p, ROOT))
print()
print('=== test_camellia.c -- does it use KAT vectors? ===')
p = os.path.join(ROOT, 'tests/soft/test_camellia.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
for m in re.finditer(r'.*(KAT|kat|vector|COUNT).*', s):
    line_no = s[:m.start()].count('\n') + 1
    print('  %4d: %s' % (line_no, m.group(0).strip()[:100]))

