#!/usr/bin/env python3
# SP316: scan TLS tag comparison paths -- where are tags compared in TLS?
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
hits = []
for p in glob.glob(os.path.join(ROOT, 'src/**/*.c'), recursive=True) + \
         glob.glob(os.path.join(ROOT, 'src/**/*.h'), recursive=True):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    if 'tag' in s.lower() and ('tls' in p.lower() or 'aead' in p.lower()):
        for i, line in enumerate(s.splitlines()):
            if re.search(r'tag.*(?:equal|cmp|compare|verify)', line, re.I):
                hits.append((os.path.relpath(p, ROOT), i + 1, line.strip()[:90]))
print('=== TLS tag comparison sites: %d ===' % len(hits))
for rel, ln, txt in hits[:20]:
    print('  %-44s %4d: %s' % (rel, ln, txt))

