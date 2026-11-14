#!/usr/bin/env python3
# SP285: does check-doc-signatures.py's DECL match multi-line header decls?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

DECL = re.compile(
    r'(?:AEAD_API\s+|static\s+|inline\s+|extern\s+|const\s+)*'
    r'([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
    re.S)

# Count header declarations matched.
total_lines = 0
matched = 0
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = re.sub(r'/\*.*?\*/', '', io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read(), flags=re.S)
    for line in t.splitlines():
        if 'AEAD_API' in line:
            total_lines += 1
    matched += len(DECL.findall(t))
print('AEAD_API lines: %d' % total_lines)
print('DECL matches in headers: %d' % matched)

