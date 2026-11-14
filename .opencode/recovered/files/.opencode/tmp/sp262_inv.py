#!/usr/bin/env python3
# SP262: inventory struct/typedef definitions in docs vs headers.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

# Header: "typedef struct ... { ... } name;" or "struct name { ... };"
HDR_STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
HDR_NAMED = re.compile(r'struct\s+([A-Za-z_][A-Za-z0-9_]*)\s*\{([^}]*)\}\s*;', re.S)

hdr_structs = {}
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
                               errors='replace').read())
    for m in HDR_STRUCT.finditer(t):
        name = m.group(3)
        body = m.group(2)
        fields = [f.strip() for f in body.split(';') if f.strip()]
        hdr_structs[name] = fields
    for m in HDR_NAMED.finditer(t):
        hdr_structs.setdefault('struct ' + m.group(1), None)

print('=== header structs: %d ===' % len(hdr_structs))

# Docs: find struct definitions in code blocks.
doc_structs = {}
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
            for sm in HDR_STRUCT.finditer(blk):
                doc_structs.setdefault(sm.group(3), []).append(
                    (os.path.relpath(p, ROOT), sm.group(2)))
            for sm in HDR_NAMED.finditer(blk):
                doc_structs.setdefault('struct ' + sm.group(1), []).append(
                    (os.path.relpath(p, ROOT), sm.group(2)))

print('=== doc struct names: %d ===' % len(doc_structs))
print('=== doc names not in headers: %d ===' % len(
    [n for n in doc_structs if n not in hdr_structs]))
for n in sorted(n for n in doc_structs if n not in hdr_structs):
    print('  %-40s %s' % (n, doc_structs[n][0][0]))

