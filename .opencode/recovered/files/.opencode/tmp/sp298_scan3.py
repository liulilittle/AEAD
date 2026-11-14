#!/usr/bin/env python3
# SP298: check-doc-field-comments.py's STRUCT regex [^}]* -- a struct body
# containing a '}' inside a COMMENT is truncated.  But strip_comments is NOT
# applied before STRUCT.finditer in the header scan!  Check.
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
# does the gate strip comments before STRUCT?
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-field-comments.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
print('gate STRUCT pattern:', g.STRUCT.pattern[:60])
# check: does the gate apply strip_comments to the header text?
import inspect
src = inspect.getsource(g)
print('strip_comments in module:', 'strip_comments' in dir(g))
# count structs with '}' in a comment
trunc = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in STRUCT.finditer(text):
        body = m.group(2)
        if '}' in body:
            trunc.append((fn, m.group(3)))
print('=== struct bodies with } (pre-strip): %d ===' % len(trunc))
for fn, st in trunc[:10]:
    print('  %-22s %s' % (fn, st))

