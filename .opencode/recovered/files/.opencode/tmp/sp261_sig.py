#!/usr/bin/env python3
# SP261: compare inlined prototype signatures in docs/api/*.md against headers.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs/api')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

def norm(s):
    s = re.sub(r'/\*.*?\*/', ' ', s, flags=re.S)
    s = re.sub(r'\s+', ' ', s)
    s = s.replace(' ,', ',').replace('( ', '(').replace(' )', ')')
    return s.strip()

# Capture a whole declaration (return type + name + params + ;).
DECL = re.compile(
    r'(?:AEAD_API\s+|static\s+|inline\s+|extern\s+|const\s+)*'
    r'([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
    re.S)

hdr = {}
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
                               errors='replace').read())
    for m in DECL.finditer(t):
        hdr.setdefault(m.group(2), set()).add(
            norm('%s %s(%s)' % (m.group(1), m.group(2), m.group(3))))

pairs = []
for fn in sorted(os.listdir(DOCS)):
    if fn.endswith('.en.md'):
        pairs.append((os.path.join(DOCS, fn), os.path.join(DOCS, fn[:-6] + '.zh.md')))

# Which doc files actually inline prototypes?
files_with_decls = []
for en, zh in pairs:
    if not os.path.exists(en):
        continue
    t = io.open(en, encoding='utf-8', errors='replace').read()
    hits = [m for m in DECL.finditer(t)]
    if hits:
        files_with_decls.append((os.path.basename(en), len(hits)))
print('=== docs/api files inlining prototypes: %d of %d ===' % (len(files_with_decls), len(pairs)))
for n, c in files_with_decls:
    print('  %-34s %d' % (n, c))

diffs = []
for en, zh in pairs:
    if not os.path.exists(en):
        continue
    for p in (en, zh):
        t = io.open(p, encoding='utf-8', errors='replace').read()
        for m in DECL.finditer(t):
            n = m.group(2)
            if n not in hdr:
                continue
            got = norm('%s %s(%s)' % (m.group(1), m.group(2), m.group(3)))
            if got not in hdr[n]:
                diffs.append((os.path.relpath(p, ROOT), n, got,
                              sorted(hdr[n])[0]))
print()
print('=== signature mismatches: %d ===' % len(diffs))
for f, n, got, want in diffs[:30]:
    print('  %s :: %s' % (f, n))
    print('    doc:  %s' % got[:90])
    print('    hdr:  %s' % want[:90])

