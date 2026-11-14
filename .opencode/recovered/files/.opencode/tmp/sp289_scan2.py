#!/usr/bin/env python3
# SP289: check-doc-typedefs.py's TYPEDEF with re.S and [^;{}]+? can span
# lines.  Does it match a typedef whose type part wraps across lines?
# And does it match a typedef inside a doc block's comment?
# Also: the gate's `blocks()` only matches ```lang\n...``` -- a block that
# starts immediately with a typedef on the SAME line as the fence is missed.
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs')

TYPEDEF = re.compile(r'typedef\s+([^;{}]+?)\s+([A-Za-z_][A-Za-z0-9_]*)\s*;', re.S)

def blocks(t):
    return [m.group(1) for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S)]

# (a) fence-with-content-on-same-line blocks
same_line = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    for fn in sorted(filenames):
        if not fn.endswith('.md'):
            continue
        t = io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'```[a-zA-Z]*[^\n]*\n', t):
            # content on the fence line?
            pass
        # simpler: any ``` line with non-whitespace after the language
        for m in re.finditer(r'```([a-zA-Z]*)([^\n]*)\n', t):
            if m.group(2).strip():
                same_line.append((os.path.relpath(os.path.join(dirpath, fn), ROOT),
                                  m.group(0)[:50]))
print('=== fences with content on the same line: %d ===' % len(same_line))
for rel, s in same_line[:10]:
    print('  %-40s %s' % (rel, s))

# (b) multi-line typedef in headers
print()
multi = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in TYPEDEF.finditer(t):
        if '\n' in m.group(0):
            multi.append((fn, m.group(2), m.group(0)[:70]))
print('=== multi-line typedefs in headers: %d ===' % len(multi))
for fn, name, s in multi[:10]:
    print('  %-22s %-20s %s' % (fn, name, repr(s)))

