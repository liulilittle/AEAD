#!/usr/bin/env python3
# SP298: check-doc-enum-comments.py's MEMBERISH regex (SP279: {2,} -> +).
# Blind spot: a group header naming a member with a SHORT name (AEAD_A) is
# caught by '+'.  But a group header naming a NON-member (e.g. "SHA2 family")
# is allowed.  Is there a group header that names a member-like token that is
# NOT a member of that enum?  That would be a false positive.
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-enum-comments.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
# for each enum, collect its members
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in g.ENUM.finditer(text):
        body = m.group(2)
        members = set()
        for mm in g.MEMBER.finditer(body):
            members.add(mm.group('name'))
        # group headers
        for ln, line in enumerate(body.splitlines()):
            if '/*' not in line:
                continue
            if line.count('/*') > line.count('*/'):
                continue
            s = line.strip()
            inner = s.replace('/*', ' ').replace('*/', ' ')
            mt = g.MEMBERISH.search(inner)
            if mt and mt.group(0) not in members:
                print('%s :: %s :: header names non-member %s' % (fn, m.group(3), mt.group(0)))
print('done')

