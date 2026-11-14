#!/usr/bin/env python3
# SP261: extract REAL function declarations from docs code blocks.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

# A declaration line: starts at line start with a type-ish token, contains '(',
# and ends with ';' -- possibly spanning lines. Capture the name before '('.
DECL = re.compile(
    r'(?:^|\n)\s*(?:AEAD_API\s+|static\s+|inline\s+|extern\s+|const\s+)*'
    r'[A-Za-z_][A-Za-z0-9_ *]*?\s+([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*;',
    re.S)

hdr_names = set()
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
                               errors='replace').read())
    for m in DECL.finditer(t):
        hdr_names.add(m.group(1))

print('=== header declaration names: %d ===' % len(hdr_names))

doc_hits = {}
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    for fn in sorted(filenames):
        if not fn.endswith('.md'):
            continue
        p = os.path.join(dirpath, fn)
        t = io.open(p, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S):
            blk = m.group(1)
            if '(' not in blk or ';' not in blk:
                continue
            for dm in DECL.finditer(blk):
                n = dm.group(1)
                if n in ('main', 'if', 'for', 'while', 'switch', 'return'):
                    continue
                doc_hits.setdefault(n, []).append(
                    (os.path.relpath(p, ROOT), dm.group(0)[:70]))

print('=== declaration names in docs code blocks: %d ===' % len(doc_hits))
missing = sorted(n for n in doc_hits if n not in hdr_names)
print('=== doc declaration names NOT in headers: %d ===' % len(missing))
for n in missing:
    print('  %-34s %s' % (n, doc_hits[n][0]))
print()
print('=== sample of matching names ===')
ok = sorted(n for n in doc_hits if n in hdr_names)
print('  count: %d; first 20: %s' % (len(ok), ', '.join(ok[:20])))

