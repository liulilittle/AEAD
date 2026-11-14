#!/usr/bin/env python3
# SP265: inventory macro families in docs vs headers.
# A "family" is a group of macros sharing a prefix, e.g. AEAD_TLS_HS_STATE_*.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

DEFINE = re.compile(r'#define\s+([A-Z][A-Z0-9_]*)\s+(.+?)\s*(?:/\*|$)', re.M)

hdr = {}
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
                               errors='replace').read())
    for m in DEFINE.finditer(t):
        hdr[m.group(1)] = m.group(2).strip()

print('=== header macros: %d ===' % len(hdr))

doc = {}
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    for fn in sorted(filenames):
        if not fn.endswith('.md'):
            continue
        p = os.path.join(dirpath, fn)
        t = io.open(p, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S):
            blk = m.group(1)
            for dm in DEFINE.finditer(blk):
                doc.setdefault(dm.group(1), []).append(
                    (os.path.relpath(p, ROOT), dm.group(2).strip()))

print('=== doc macros: %d ===' % len(doc))
missing = [n for n in doc if n not in hdr]
print('=== doc names not in headers: %d ===' % len(missing))
for n in sorted(missing)[:20]:
    print('  %-40s %s' % (n, doc[n][0][0]))

diffs = []
for name, occ in sorted(doc.items()):
    if name not in hdr:
        continue
    for rel, got in occ:
        if got != hdr[name]:
            diffs.append((rel, name, got, hdr[name]))
print()
print('=== value mismatches: %d ===' % len(diffs))
for rel, name, got, want in diffs[:20]:
    print('%s :: %s' % (rel, name))
    print('  doc: %s' % got)
    print('  hdr: %s' % want)

