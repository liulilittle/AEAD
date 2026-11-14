#!/usr/bin/env python3
# SP345: find unused AEAD_INLINE helpers, EXCLUDING the definition file.
import io, os, re
ROOT = '/mnt/f/AEAD'
def_file = os.path.join(ROOT, 'src/core/aead_internal.h')
s = io.open(def_file, encoding='utf-8', errors='replace').read()
names = re.findall(r'AEAD_INLINE\s+\w+\s+(aead_\w+)\s*\(', s)
print('AEAD_INLINE helpers: %d' % len(names))
corpus = []
for d in ['src', 'tests', 'bench', 'include']:
    for dp, dn, fn in os.walk(os.path.join(ROOT, d)):
        for f in fn:
            if f.endswith(('.c', '.h', '.cpp', '.hpp')):
                full = os.path.join(dp, f)
                if os.path.abspath(full) == os.path.abspath(def_file):
                    continue
                try:
                    corpus.append(io.open(full, encoding='utf-8', errors='replace').read())
                except Exception:
                    pass
text = '\n'.join(corpus)
unused = [n for n in names if text.count(n) == 0]
print('unused (no reference outside aead_internal.h): %d' % len(unused))
for n in unused:
    print('  ' + n)

