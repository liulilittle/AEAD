#!/usr/bin/env python3
# SP261: inventory function prototypes/declarations inlined in docs vs headers.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs')

# Strip block comments.
def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

# Header prototypes: name immediately followed by '(' at the end of a
# declaration, and ending with ';' (not a definition with a body).
PROTO = re.compile(r'\b([a-z_][a-z0-9_]*)\s*\(', re.S)

hdr_names = set()
hdr_decls = {}
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    p = os.path.join(HDR, fn)
    t = strip_comments(io.open(p, encoding='utf-8', errors='replace').read())
    for m in PROTO.finditer(t):
        n = m.group(1)
        if n in ('if', 'for', 'while', 'switch', 'sizeof', 'return', 'defined',
                 'AEAD_TEST', 'AEAD_API', 'AEAD_INLINE', 'AEAD_NONNULL'):
            continue
        hdr_names.add(n)
        hdr_decls.setdefault(n, set()).add(fn)

# Docs: find fenced code blocks containing C declarations.
def fenced_blocks(t):
    out = []
    for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S):
        out.append(m.group(1))
    return out

doc_hits = {}
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    for fn in sorted(filenames):
        if not fn.endswith('.md'):
            continue
        p = os.path.join(dirpath, fn)
        t = io.open(p, encoding='utf-8', errors='replace').read()
        for bi, blk in enumerate(fenced_blocks(t)):
            if '(' not in blk or ';' not in blk:
                continue
            for m in PROTO.finditer(blk):
                n = m.group(1)
                if n in ('if', 'for', 'while', 'switch', 'sizeof', 'return'):
                    continue
                doc_hits.setdefault(n, []).append((os.path.relpath(p, ROOT), bi))

print('=== header prototype names: %d ===' % len(hdr_names))
print('=== names appearing in docs code blocks: %d ===' % len(doc_hits))
missing = sorted(n for n in doc_hits if n not in hdr_names)
print('=== doc names NOT in headers: %d ===' % len(missing))
for n in missing[:40]:
    print('  %-40s %s' % (n, doc_hits[n][:3]))

