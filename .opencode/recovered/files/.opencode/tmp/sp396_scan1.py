#!/usr/bin/env python3
# SP396: locate block_decrypt/block_encrypt call sites and all *_decrypt ops
# field references in mode layer.
import io, os, re
ROOT = '/mnt/f/AEAD'
src_dir = os.path.join(ROOT, 'src')

# block_decrypt / block_encrypt call sites in aead_block_api.c
p = os.path.join(ROOT, 'src/core/aead_block_api.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
for fn in ['block_decrypt', 'block_encrypt']:
    calls = []
    for m in re.finditer(r'\b%s\s*\(' % fn, s):
        depth = 1
        i = m.end()
        arg = ''
        while i < len(s) and depth > 0:
            c = s[i]
            if c == '(':
                depth += 1
            elif c == ')':
                depth -= 1
                if depth == 0:
                    break
            arg += c
            i += 1
        line = s[:m.start()].count('\n') + 1
        calls.append((line, ' '.join(arg.split())))
    print('%s call sites in aead_block_api.c: %d' % (fn, len(calls)))
    for line, arg in calls:
        print('  :%-5d %s' % (line, arg[:80]))
print()

# decrypt ops fields across src
fields = ['aes_decrypt_block', 'sm4_decrypt_block', 'aes_decrypt_blocks',
          'sm4_decrypt_blocks', 'aes_cbc_decrypt']
for f in fields:
    hits = []
    for root, dirs, files in os.walk(src_dir):
        for fn in files:
            if not fn.endswith('.c'):
                continue
            fp = os.path.join(root, fn)
            fs = io.open(fp, encoding='utf-8', errors='replace').read()
            for m in re.finditer(r'->%s\b' % f, fs):
                rel = fp.replace(ROOT + '/', '')
                line = fs[:m.start()].count('\n') + 1
                hits.append('%s:%d' % (rel, line))
    print('%s: %d refs' % (f, len(hits)))
    for h in hits[:12]:
        print('  %s' % h)
    print()

