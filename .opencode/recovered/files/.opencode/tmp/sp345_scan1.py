#!/usr/bin/env python3
# SP345: find other unused AEAD_INLINE helpers in aead_internal.h.
import io, os, re, glob, subprocess
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/core/aead_internal.h')
s = io.open(p, encoding='utf-8', errors='replace').read()
# extract AEAD_INLINE function names
names = re.findall(r'AEAD_INLINE\s+\w+\s+(aead_\w+)\s*\(', s)
print('AEAD_INLINE helpers: %d' % len(names))
# build corpus of src/ + tests/ + bench/ + include/ (excluding the definition file)
corpus = []
for d in ['src', 'tests', 'bench', 'include']:
    for dp, dn, fn in os.walk(os.path.join(ROOT, d)):
        for f in fn:
            if f.endswith(('.c', '.h', '.cpp', '.hpp')):
                try:
                    corpus.append(io.open(os.path.join(dp, f), encoding='utf-8', errors='replace').read())
                except Exception:
                    pass
text = '\n'.join(corpus)
unused = []
for n in names:
    # count occurrences outside the definition file
    cnt = text.count(n)
    if cnt == 0:
        unused.append(n)
print('unused (no reference outside aead_internal.h): %d' % len(unused))
for n in unused:
    print('  ' + n)

