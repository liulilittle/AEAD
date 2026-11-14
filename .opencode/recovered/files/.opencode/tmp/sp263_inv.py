#!/usr/bin/env python3
# SP263: inventory enum definitions in docs vs headers.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

def members_of(body):
    body = strip_comments(body)
    out = []
    for f in body.split(','):
        f = re.sub(r'\s+', ' ', f).strip()
        if f:
            out.append(f)
    return out

hdr = {}
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
                               errors='replace').read())
    for m in ENUM.finditer(t):
        hdr[m.group(3)] = members_of(m.group(2))

print('=== header enums: %d ===' % len(hdr))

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
            if '{' not in blk:
                continue
            for em in ENUM.finditer(blk):
                doc.setdefault(em.group(3), []).append(
                    (os.path.relpath(p, ROOT), members_of(em.group(2))))

print('=== doc enum names: %d ===' % len(doc))
print('=== doc names not in headers: %d ===' % len(
    [n for n in doc if n not in hdr]))
for n in sorted(n for n in doc if n not in hdr):
    print('  %-40s %s' % (n, doc[n][0][0]))

diffs = []
for name, occ in sorted(doc.items()):
    if name not in hdr:
        continue
    for rel, got in occ:
        if got != hdr[name]:
            diffs.append((rel, name, got, hdr[name]))
print()
print('=== member mismatches: %d ===' % len(diffs))
for rel, name, got, want in diffs:
    print('%s :: %s' % (rel, name))
    print('  doc: %s' % got)
    print('  hdr: %s' % want)

