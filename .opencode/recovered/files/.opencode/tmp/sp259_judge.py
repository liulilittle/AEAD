#!/usr/bin/env python3
import os, re, io
ROOT = '/mnt/f/AEAD'
D = os.path.join(ROOT, 'docs/api')

for doc, name in [('aead_ed448.en.md', 'AEAD_ED448_MAGIC'),
                  ('aead_kdf.en.md', 'AEAD_HKDF_MAX_OUT_BYTES')]:
    txt = io.open(os.path.join(D, doc), encoding='utf-8', errors='replace').read()
    print('=== %s: %s ===' % (doc, name))
    if name in txt:
        i = txt.find(name)
        ln = txt[:i].count('\n') + 1
        print('  mentioned at line %d: %s' % (ln, txt.split('\n')[ln - 1].strip()[:80]))
    else:
        print('  NOT MENTIONED anywhere in the doc')
    # what is it in the header?
    for f in os.listdir(os.path.join(ROOT, 'include/aead')):
        if not f.endswith('.h'):
            continue
        ht = io.open(os.path.join(ROOT, 'include/aead', f), encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'#\s*define\s+%s\s+([^\n]*)' % re.escape(name), ht):
            ln = ht[:m.start()].count('\n') + 1
            print('  header %s:%d = %s' % (f, ln, m.group(1).strip()[:70]))
    print()

