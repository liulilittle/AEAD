#!/usr/bin/env python3
# SP293: verify the 6 guide pairs are now scanned and their differences are
# correctly classified (comment-only -> identical).
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-pair-consistency.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
import os
ROOT = '/mnt/f/AEAD'
gd = os.path.join(ROOT, 'docs/guide')
for f in sorted(os.listdir(gd)):
    if not f.endswith('.en.md'):
        continue
    en = os.path.join(gd, f)
    zh = os.path.join(gd, f[:-6] + '.zh.md')
    if not os.path.exists(zh):
        continue
    eb = g.fences(en)
    zb = g.fences(zh)
    diffs = [k for k in range(min(len(eb), len(zb))) if g.code_only(eb[k]) != g.code_only(zb[k])]
    print('%-24s blocks en=%d zh=%d differing=%s' % (f, len(eb), len(zb), diffs))

