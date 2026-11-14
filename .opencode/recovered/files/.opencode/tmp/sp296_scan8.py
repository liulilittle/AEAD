#!/usr/bin/env python3
# SP296: aead_aead_params has 15 fields, 0 commented, and the report truncates
# to 6 ("mode, key, siv_key, raw...").  The truncation hides 9 field names.
# Is this a defect?  The report is informational.  But a reader cannot see
# the full list -> the report is incomplete.
# Check how many structs have >6 missing fields.
import importlib.util
spec = importlib.util.spec_from_file_location(
    'g', '/mnt/f/AEAD/scripts/check-doc-field-comments.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs/api')
doc_text = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    for fn in filenames:
        if fn.endswith('.md'):
            doc_text.append(io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read())
all_doc = '\n'.join(doc_text)
truncated = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in g.STRUCT.finditer(t):
        st = m.group(3)
        body = m.group(2)
        documented = bool(re.search(r'\b%s\b' % re.escape(st), all_doc))
        if not documented:
            continue
        names = [mm.group('name') for mm in g.FIELD.finditer(body)]
        commented = set()
        for mm in g.FIELD.finditer(body):
            if mm.group('comment'):
                commented.add(mm.group('name'))
        miss = [n for n in names if n not in commented]
        if len(miss) > 6:
            truncated.append((fn, st, len(miss)))
print('=== documented structs with >6 un-commented fields: %d ===' % len(truncated))
for fn, st, n in truncated[:10]:
    print('  %-22s %-28s %d missing' % (fn, st, n))

