#!/usr/bin/env python3
# SP301: DECL_STAR and DECL may match the SAME declaration (a * return type
# satisfies both).  If so, the same doc declaration is checked twice --
# harmless for the set-membership test, but the `abbrev` counter could be
# double-counted, and a ghost could be reported twice.
# Check whether any header/doc declaration matches BOTH regexes.
import importlib.util, io, os, re
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-signatures.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)

# A declaration like "const char *aead_foo(int x);"
sample = 'const char *aead_foo(int x);'
m1 = g.DECL.search(sample)
m2 = g.DECL_STAR.search(sample)
print('DECL match:', bool(m1), m1.groups() if m1 else None)
print('DECL_STAR match:', bool(m2), m2.groups() if m2 else None)
print('both match:', bool(m1) and bool(m2))
print()
# does the real tree have any doc block where DECL and DECL_STAR both match?
ROOT = '/mnt/f/AEAD'
for fn in sorted(os.listdir(os.path.join(ROOT, 'docs/api'))):
    if not fn.endswith('.md'):
        continue
    t = io.open(os.path.join(ROOT, 'docs/api', fn), encoding='utf-8', errors='replace').read()
    for block in g.code_blocks(t):
        block = g.strip_comments(block)
        for m1 in g.DECL.finditer(block):
            for m2 in g.DECL_STAR.finditer(block):
                if m1.group(2) == m2.group(2) and m1.start() == m2.start():
                    print('BOTH: %s :: %s' % (fn, m1.group(2)))
                    break
print('done')

