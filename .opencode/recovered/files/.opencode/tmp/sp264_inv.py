#!/usr/bin/env python3
# SP264: inventory plain typedef aliases in docs vs headers.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

# Plain typedef: "typedef <type> <name>;" -- NOT struct/enum/union bodies.
TYPEDEF = re.compile(r'typedef\s+([^;{}]+?)\s+([A-Za-z_][A-Za-z0-9_]*)\s*;', re.S)

def norm(s):
    return re.sub(r'\s+', ' ', s).strip()

hdr = {}
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
                               errors='replace').read())
    for m in TYPEDEF.finditer(t):
        hdr.setdefault(m.group(2), set()).add(norm(m.group(1)))

print('=== header typedef names: %d ===' % len(hdr))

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
            if '{' in blk:
                continue
            for tm in TYPEDEF.finditer(blk):
                doc.setdefault(tm.group(2), []).append(
                    (os.path.relpath(p, ROOT), norm(tm.group(1))))

print('=== doc typedef names: %d ===' % len(doc))
missing = [n for n in doc if n not in hdr]
print('=== doc names not in headers: %d ===' % len(missing))
for n in sorted(missing):
    print('  %-36s %s' % (n, doc[n][0]))

diffs = []
for name, occ in sorted(doc.items()):
    if name not in hdr:
        continue
    for rel, got in occ:
        if got not in hdr[name]:
            diffs.append((rel, name, got, sorted(hdr[name])[0]))
print()
print('=== underlying-type mismatches: %d ===' % len(diffs))
for rel, name, got, want in diffs:
    print('%s :: %s' % (rel, name))
    print('  doc: %s' % got)
    print('  hdr: %s' % want)

