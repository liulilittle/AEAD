#!/usr/bin/env python3
# SP364: extract GHASH slot from shipped x86 ops tables using macro arg count.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/x86/x86_ops.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
shipped = s.split('#else /* shipped build', 1)[1]

# macro invocation: aead_x_ops = AEAD_X86_TABLE(arg1, arg2, ..., arg22)
pat = re.compile(r'const aead_backend_ops\s+(\w+)\s*=\s*AEAD_X86_TABLE\((.*?)\);', re.S)
for m in pat.finditer(shipped):
    name, args = m.group(1), m.group(2)
    # split on commas at depth 0 (no parens in these args, but be safe)
    parts = [a.strip() for a in args.split(',')]
    print('%-24s nargs=%2d ghash(arg9)=%-24s aes(arg1)=%-24s fused(arg11)=%s' % (
        name, len(parts), parts[8] if len(parts) > 8 else '?',
        parts[0] if parts else '?', parts[10] if len(parts) > 10 else '?'))

