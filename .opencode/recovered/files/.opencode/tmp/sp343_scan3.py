#!/usr/bin/env python3
# SP343: for each $(... | ...) assignment, does the next line test its status?
import io, os, glob, re
ROOT = '/mnt/f/AEAD'
pat = re.compile(r'^\s*([A-Za-z_][A-Za-z0-9_]*)=(\$\(.*\|.*\))\s*$')
risky = []
for p in glob.glob(os.path.join(ROOT, 'scripts', '**', '*.sh'), recursive=True):
    lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
    for i, l in enumerate(lines):
        m = pat.match(l)
        if not m:
            continue
        var = m.group(1)
        # look ahead: is the variable's emptiness/status tested?
        for j in range(i + 1, min(i + 4, len(lines))):
            t = lines[j].strip()
            if re.search(r'if\s+.*\$\{?%s\b' % re.escape(var), t) or \
               re.search(r'\[.*-z\s+"\$%s"' % re.escape(var), t) or \
               re.search(r'\[.*-n\s+"\$%s"' % re.escape(var), t):
                risky.append((os.path.relpath(p, ROOT), i + 1, j + 1,
                              l.strip()[:70], t[:60]))
                break
            if t and not t.startswith('#'):
                break
print('assignments whose value is tested after: %d' % len(risky))
for h in risky:
    print('  %s: assign@%d test@%d' % h[:3])
    print('    assign: %s' % h[3])
    print('    test  : %s' % h[4])

