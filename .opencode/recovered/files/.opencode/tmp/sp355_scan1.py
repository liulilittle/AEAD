#!/usr/bin/env python3
# SP355: scan public helpers in aead_common.h for call sites and doc coverage.
import io, os, re
ROOT = '/mnt/f/AEAD'
hdr = os.path.join(ROOT, 'include/aead/aead_common.h')
s = io.open(hdr, encoding='utf-8', errors='replace').read()
# public AEAD_API functions declared in this header
apis = re.findall(r'AEAD_API\s+[\w\s\*]+?\b(aead_\w+)\s*\(', s)
print('AEAD_API in aead_common.h: %d' % len(apis))
for a in apis:
    print('  ' + a)
print()
# build corpus: src/, tests/, bench/ (excluding include/)
corpus = []
for d in ['src', 'tests', 'bench']:
    for dp, dn, fn in os.walk(os.path.join(ROOT, d)):
        for f in fn:
            if f.endswith(('.c', '.h', '.cpp', '.hpp')):
                try:
                    corpus.append(io.open(os.path.join(dp, f), encoding='utf-8', errors='replace').read())
                except Exception:
                    pass
text = '\n'.join(corpus)
print('=== call-site counts (src/tests/bench) ===')
for a in apis:
    cnt = text.count(a)
    print('  %-32s %d' % (a, cnt))

