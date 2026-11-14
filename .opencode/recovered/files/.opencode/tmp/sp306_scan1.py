#!/usr/bin/env python3
# SP306: check ROOT constant consistency across gate scripts.
import io, os, re
ROOT = '/mnt/f/AEAD'
SCRIPTS = os.path.join(ROOT, 'scripts')
vals = {}
for f in sorted(os.listdir(SCRIPTS)):
    if not f.endswith('.py'):
        continue
    s = io.open(os.path.join(SCRIPTS, f), encoding='utf-8', errors='replace').read()
    m = re.search(r"^ROOT\s*=\s*'([^']*)'", s, re.M)
    if m:
        vals.setdefault(m.group(1), []).append(f)
print('=== ROOT values ===')
for v, fs in vals.items():
    print('  %-24s %d scripts' % (v, len(fs)))
    for f in sorted(fs)[:5]:
        print('      ' + f)

