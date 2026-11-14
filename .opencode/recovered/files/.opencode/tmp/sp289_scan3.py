#!/usr/bin/env python3
# SP289: the 14 "multi-line" header typedefs are the ctx_owner aliases whose
# TYPEDEF match spans lines (the type part wraps).  The gate's norm()
# collapses whitespace, so the type comparison works.  But the DOC blocks:
# are the doc inlined typedefs also multi-line?  And does the gate's
# blocks() miss a typedef that spans a fence boundary?
import io, os, re
ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs')
TYPEDEF = re.compile(r'typedef\s+([^;{}]+?)\s+([A-Za-z_][A-Za-z0-9_]*)\s*;', re.S)
def blocks(t):
    return [m.group(1) for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S)]
multi_doc = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    for fn in sorted(filenames):
        if not fn.endswith('.md'):
            continue
        t = io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read()
        for b in blocks(t):
            for m in TYPEDEF.finditer(b):
                if '\n' in m.group(0):
                    multi_doc.append((os.path.relpath(os.path.join(dirpath, fn), ROOT),
                                      m.group(2), m.group(0)[:60]))
print('=== multi-line typedefs in doc blocks: %d ===' % len(multi_doc))
for rel, name, s in multi_doc[:10]:
    print('  %-40s %-16s %s' % (rel, name, repr(s)))

