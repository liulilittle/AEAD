#!/usr/bin/env python3
# SP296: the probe's own print (from importing the gate) is mixed in.  The
# truncation list: aead_alg_info (5 missing) and aead_aead_params (15 missing,
# only 6 shown).  So the report IS truncated for aead_aead_params.
# Is this a defect worth fixing?  The report is informational, but a reader
# cannot see the full list.  Fix: print ALL missing fields (no [:6] truncation).
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-field-comments.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in g.STRUCT.finditer(t):
        if m.group(3) == 'aead_aead_params':
            body = m.group(2)
            names = [mm.group('name') for mm in g.FIELD.finditer(body)]
            commented = set(mm.group('name') for mm in g.FIELD.finditer(body) if mm.group('comment'))
            miss = [n for n in names if n not in commented]
            print('aead_aead_params: %d fields, %d missing: %s' % (len(names), len(miss), miss))

