#!/usr/bin/env python3
# SP358: audit every aead_hdr_valid call site -- is the return value checked?
import io, os, re, glob
ROOT = '/mnt/f/AEAD'
calls = []
for d in ['src']:
    for dp, dn, fn in os.walk(os.path.join(ROOT, d)):
        for f in fn:
            if f.endswith('.c'):
                p = os.path.join(dp, f)
                lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
                for i, l in enumerate(lines):
                    if 'aead_hdr_valid(' in l:
                        calls.append((os.path.relpath(p, ROOT), i + 1, l.strip()))
print('total call sites: %d' % len(calls))
unchecked = []
for path, ln, line in calls:
    # a checked call has ! or if( or == 0 or assignment to a var that is later tested
    if re.search(r'if\s*\(\s*!|if\s*\(\s*aead_hdr_valid|=\s*aead_hdr_valid|==\s*0|!=\s*0', line):
        continue
    unchecked.append((path, ln, line))
print('unchecked (return value ignored?): %d' % len(unchecked))
for u in unchecked:
    print('  %s:%d: %s' % u)

