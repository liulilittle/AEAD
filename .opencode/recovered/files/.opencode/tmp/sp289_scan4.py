#!/usr/bin/env python3
# SP289: check-doc-typedefs.py's TYPEDEF [^;{}]+? with re.S -- the type part
# can contain newlines but not ';' or '{' or '}'.  A typedef like
# "typedef struct foo bar;" would be matched (type="struct foo").  Is that
# intended?  The gate says "plain typedefs ... carry no body".  A
# "typedef struct foo bar;" has no body but the type is a struct tag.
# Check: does the header have such typedefs, and does the gate compare them?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
TYPEDEF = re.compile(r'typedef\s+([^;{}]+?)\s+([A-Za-z_][A-Za-z0-9_]*)\s*;', re.S)
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in TYPEDEF.finditer(t):
        typ = m.group(1).strip()
        if 'struct' in typ or 'enum' in typ or 'union' in typ:
            print('%s :: %s :: type=%r' % (fn, m.group(2), typ[:60]))

