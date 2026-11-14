#!/usr/bin/env python3
# SP364: extract GHASH slot (9th field) from shipped x86 ops tables.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/x86/x86_ops.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
# shipped branch is after '#else /* shipped build'
shipped = s.split('#else /* shipped build', 1)[1]
pat = re.compile(r'const aead_backend_ops\s+(\w+)\s*=\s*\{(.*?)\n\};', re.S)
for m in pat.finditer(shipped):
    name, body = m.group(1), m.group(2)
    fields = [f.strip() for f in body.split(',')]
    # 24 fields expected; ghash is index 8
    gh = fields[8] if len(fields) > 8 else '?'
    aes = fields[0] if fields else '?'
    fused = fields[10] if len(fields) > 10 else '?'
    print('%-24s nfields=%2d ghash=%-24s aes=%-24s fused=%s' % (name, len(fields), gh, aes, fused))

