#!/usr/bin/env python3
# SP342: scan for pipeline followed by $? capture (PIPESTATUS family).
# Pattern: a line with a pipe, then within 3 lines a `rc=$?` or `if [ $? ... ]`.
import io, os, glob, re
ROOT = '/mnt/f/AEAD'
hits = []
for p in glob.glob(os.path.join(ROOT, 'scripts', '**', '*.sh'), recursive=True):
    s = io.open(p, encoding='utf-8', errors='replace').read()
    lines = s.splitlines()
    for i, l in enumerate(lines):
        if '|' not in l or '# ' in l.split('|')[0]:
            continue
        # look ahead up to 4 lines for $? usage
        for j in range(i + 1, min(i + 5, len(lines))):
            t = lines[j].strip()
            if re.search(r'\$\?|PIPESTATUS', t):
                hits.append((os.path.relpath(p, ROOT), i + 1, j + 1,
                             l.strip()[:80], t[:60]))
                break
            if t and not t.startswith('#') and not t.startswith('|'):
                break
print('hits: %d' % len(hits))
for h in hits:
    print('  %s: pipe@%d rc@%d' % h[:3])
    print('    pipe: %s' % h[3])
    print('    rc  : %s' % h[4])

