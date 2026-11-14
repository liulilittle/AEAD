#!/usr/bin/env python3
# SP341: broader scan -- any rc=$? that is NOT immediately after a command.
import io, os, glob, re
ROOT = '/mnt/f/AEAD'
hits = []
for p in glob.glob(os.path.join(ROOT, 'scripts', '**', '*.sh'), recursive=True):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    lines = s.splitlines()
    for i, l in enumerate(lines):
        m = re.match(r'^\s*(local\s+)?rc=\$\?', l)
        if not m:
            continue
        # check the previous non-blank, non-comment line
        prev = ''
        for k in range(i - 1, -1, -1):
            t = lines[k].strip()
            if t and not t.startswith('#'):
                prev = t
                break
        # if prev is `fi` or `else` or `then` -> suspicious
        if re.match(r'^(fi|else|then)\b', prev) or prev == 'fi':
            hits.append((os.path.relpath(p, ROOT), i + 1, prev, l.strip()))
        elif 'if ' in prev and 'then' not in prev:
            hits.append((os.path.relpath(p, ROOT), i + 1, prev, l.strip()))
print('hits: %d' % len(hits))
for h in hits:
    print('  %s:%d  prev=%r  line=%r' % h)

