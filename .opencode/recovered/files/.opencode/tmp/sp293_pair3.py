#!/usr/bin/env python3
# SP293: check-doc-pair-consistency.py's strip_comments removes /* */ and
# // -- but a code block containing a URL ("http://...") or a string literal
# with "//" would be corrupted.  Check the docs.
import io, os, re
ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs')
hits = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    for fn in sorted(filenames):
        if not fn.endswith('.md'):
            continue
        t = io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'```[a-zA-Z]*\n(.*?)```', t, re.S):
            body = m.group(1)
            if 'http://' in body or 'https://' in body:
                hits.append((os.path.relpath(os.path.join(dirpath, fn), ROOT), 'url'))
            if re.search(r'"[^"]*//[^"]*"', body):
                hits.append((os.path.relpath(os.path.join(dirpath, fn), ROOT), 'string//'))
print('=== code blocks with // in strings/urls: %d ===' % len(hits))
for rel, k in hits[:10]:
    print('  %-40s %s' % (rel, k))

