#!/usr/bin/env python3
# SP285: which AEAD_API lines does DECL miss?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

DECL = re.compile(
    r'(?:AEAD_API\s+|static\s+|inline\s+|extern\s+|const\s+)*'
    r'([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
    re.S)

missed = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    raw = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    t = re.sub(r'/\*.*?\*/', '', raw, flags=re.S)
    matched_lines = set()
    for m in DECL.finditer(t):
        start = t.count('\n', 0, m.start())
        end = t.count('\n', 0, m.end())
        for ln in range(start, end + 1):
            matched_lines.add(ln)
    for i, line in enumerate(t.splitlines()):
        if 'AEAD_API' in line and i not in matched_lines:
            missed.append((fn, i + 1, line.strip()[:80]))

print('AEAD_API lines NOT in any DECL match: %d' % len(missed))
for fn, ln, s in missed[:20]:
    print('  %s :: %d :: %s' % (fn, ln, s))

