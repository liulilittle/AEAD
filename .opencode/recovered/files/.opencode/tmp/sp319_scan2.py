#!/usr/bin/env python3
# SP319: find the primitive dispatch table in perf-floor-gate.sh.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'scripts/perf-floor-gate.sh')
s = io.open(p, encoding='utf-8', errors='replace').read()
# look for case/esac or a list of primitive names
for pat in [r'case\s+"\$primitive', r'case\s+"\$prim', r'known-gap', r'KNOWN_GAP']:
    m = re.search(pat, s)
    if m:
        i = m.start()
        print('=== pattern %s at %d ===' % (pat, i))
        print(s[max(0, i - 200):i + 600])
        print()

