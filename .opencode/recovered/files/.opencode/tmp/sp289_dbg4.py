#!/usr/bin/env python3
# SP289: the gate PASSES, so the 'bytes' typedef is in the header dict but
# not in any doc block (checked=17).  The defect is that the header dict
# contains a phantom typedef whose type is comment text.  Does any doc block
# inline a 'bytes' typedef?  If not, the phantom is harmless today.
import io, os, re
ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs')
TYPEDEF = re.compile(r'typedef\s+([^;{}]+?)\s+([A-Za-z_][A-Za-z0-9_]*)\s*;', re.S)
def blocks(t):
    return [m.group(1) for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S)]
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    for fn in sorted(filenames):
        if not fn.endswith('.md'):
            continue
        t = io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read()
        for b in blocks(t):
            for m in TYPEDEF.finditer(b):
                if m.group(2) == 'bytes':
                    print('%s :: bytes :: %r' % (os.path.relpath(os.path.join(dirpath, fn), ROOT),
                                                 m.group(0)[:60]))
print('done')

