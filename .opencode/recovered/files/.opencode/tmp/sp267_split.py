#!/usr/bin/env python3
# SP267: which structs are "plain data" (documented in docs/api) vs opaque
# context layouts (not documented, so field comments are optional)?
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs/api')

STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

FIELD = re.compile(
    r'^[ \t]*(?:(?P<type>[A-Za-z_][A-Za-z0-9_]*)\s+)?(?P<ptr>\*?\s*)?(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*;\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)

# Which struct names appear in docs/api?
doc_text = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    for fn in filenames:
        if fn.endswith('.md'):
            doc_text.append(io.open(os.path.join(dirpath, fn), encoding='utf-8',
                                    errors='replace').read())
all_doc = '\n'.join(doc_text)

rows = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in STRUCT.finditer(t):
        st = m.group(3)
        fields = [(mm.group('name'), mm.group('comment')) for mm in FIELD.finditer(m.group(2))]
        documented = bool(re.search(r'\b%s\b' % re.escape(st), all_doc))
        commented = sum(1 for _, c in fields if c)
        rows.append((fn, st, len(fields), commented, documented))

print('%-22s %-28s %5s %9s %s' % ('header', 'struct', 'flds', 'commented', 'in docs'))
for fn, st, n, c, d in sorted(rows):
    print('%-22s %-28s %5d %9d %s' % (fn, st, n, c, 'YES' if d else 'no'))

print()
nodoc_ungap = [(fn, st, n, c) for fn, st, n, c, d in rows if not d and c < n]
print('=== undocumented structs with SOME commented fields: %d ===' % len(nodoc_ungap))
for fn, st, n, c in nodoc_ungap:
    print('  %-22s %-28s %d/%d commented' % (fn, st, c, n))

