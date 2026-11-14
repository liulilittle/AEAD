#!/usr/bin/env python3
# SP296: 0 overlap in the header dict.  But the gate scans DOC blocks with
# both patterns too -- check for double-matching there.
import io, os, re
ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs')
DECL = re.compile(
    r'(?:AEAD_API\s+|static\s+|inline\s+|extern\s+|const\s+)*'
    r'([A-Za-z_][A-Za-z0-9_ \t\*]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
    re.S)
DECL_STAR = re.compile(
    r'(?:AEAD_API\s+|static\s+|inline\s+|extern\s+|const\s+)*'
    r'([A-Za-z_][A-Za-z0-9_ ]*\*) *([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
    re.S)
def code_blocks(t):
    return [m.group(1) for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S)]
def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)
both = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    for fn in sorted(filenames):
        if not fn.endswith('.md'):
            continue
        t = io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read()
        for b in code_blocks(t):
            bt = strip_comments(b)
            nd = set(m.group(2) for m in DECL.finditer(bt))
            ns = set(m.group(2) for m in DECL_STAR.finditer(bt))
            if nd & ns:
                both.append((os.path.relpath(os.path.join(dirpath, fn), ROOT), sorted(nd & ns)))
print('=== doc declarations matched by BOTH: %d ===' % len(both))
for rel, names in both[:10]:
    print('  %-40s %s' % (rel, names))

