#!/usr/bin/env python3
# SP289: check-doc-typedefs.py blind spots:
#  (1) TYPEDEF's [^;{}]+? with re.S can span lines -- does it match a
#      function-pointer typedef or a multi-line typedef?
#  (2) Does TYPEDEF match inside comments? (strip_comments is applied to the
#      header text, but NOT to the doc blocks!)
#  (3) Does TYPEDEF match a typedef inside a struct body in a doc block?
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

TYPEDEF = re.compile(r'typedef\s+([^;{}]+?)\s+([A-Za-z_][A-Za-z0-9_]*)\s*;', re.S)

def blocks(t):
    return [m.group(1) for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S)]

# (2) doc blocks are NOT strip_comments'd -- a comment containing a typedef
#     would be matched.
hits = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    for fn in sorted(filenames):
        if not fn.endswith('.en.md'):
            continue
        t = io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read()
        for b in blocks(t):
            for m in TYPEDEF.finditer(b):
                # is the match inside a comment?
                pre = b[:m.start()]
                # crude: count /* and */ before the match
                if pre.count('/*') > pre.count('*/'):
                    hits.append((os.path.relpath(os.path.join(dirpath, fn), ROOT),
                                 m.group(2), m.group(0)[:60]))
print('=== TYPEDEF matches inside doc comments: %d ===' % len(hits))
for rel, name, s in hits[:15]:
    print('  %-40s %-20s %s' % (rel, name, s))

# (1) multi-line / function-pointer typedefs in headers
print()
hdr_typedefs = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read())
    for m in TYPEDEF.finditer(t):
        hdr_typedefs.append((fn, m.group(2), norm(m.group(1)) if False else m.group(1)))
print('=== header typedefs: %d ===' % len(hdr_typedefs))

