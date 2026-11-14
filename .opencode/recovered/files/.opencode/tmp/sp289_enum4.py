#!/usr/bin/env python3
# SP289: aead_status has negative values -> resolve() returns None for the
# HEADER too.  The gate stores hdr[name] = None.  Then a doc inlining
# aead_status would compare against None -- what happens?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs')
def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)
ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
# Does any doc block inline aead_status?
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    for fn in sorted(filenames):
        if not fn.endswith('.md'):
            continue
        t = io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S):
            for em in ENUM.finditer(m.group(1)):
                if em.group(3) == 'aead_status':
                    print('%s :: aead_status inlined' % os.path.relpath(os.path.join(dirpath, fn), ROOT))
print('done')

