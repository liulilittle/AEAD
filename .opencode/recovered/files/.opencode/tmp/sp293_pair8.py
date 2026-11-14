#!/usr/bin/env python3
# SP293: why does the gate not report quickstart block 4?  code_only() keeps
# the '#' lines, so they should differ.  Unless the block index differs.
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-pair-consistency.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
en = '/mnt/f/AEAD/docs/guide/quickstart.en.md'
zh = '/mnt/f/AEAD/docs/guide/quickstart.zh.md'
eb = g.fences(en)
zb = g.fences(zh)
print('en blocks: %d, zh blocks: %d' % (len(eb), len(zb)))
for k in range(min(len(eb), len(zb))):
    ce = g.code_only(eb[k])
    cz = g.code_only(zb[k])
    if ce != cz:
        print('block %d differs:' % k)
        print('  en: %s' % ce)
        print('  zh: %s' % cz)

