#!/usr/bin/env python3
# SP394: locate aead_key_encrypt_block definition, aead_backend_ops struct,
# and all ops field references.
import io, os, re
ROOT = '/mnt/f/AEAD'
src_dir = os.path.join(ROOT, 'src')

def extract(s, start):
    brace = s.index('{', start)
    depth = 0
    for i in range(brace, len(s)):
        if s[i] == '{':
            depth += 1
        elif s[i] == '}':
            depth -= 1
            if depth == 0:
                return s[start:i + 1]
    return s[start:start + 2000]

# aead_key_encrypt_block
for root, dirs, files in os.walk(src_dir):
    for f in files:
        if not f.endswith('.c'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        m = re.search(r'\baead_key_encrypt_block\s*\([^)]*\)\s*\{', s)
        if m:
            print('=== aead_key_encrypt_block %s ===' % p.replace(ROOT + '/', ''))
            print(extract(s, m.start()))
            print()
            break

# aead_backend_ops struct
for root, dirs, files in os.walk(src_dir):
    for f in files:
        if not f.endswith('.h'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        m = re.search(r'typedef\s+struct[^;]*\}\s*aead_backend_ops\s*;', s, re.S)
        if m:
            print('=== aead_backend_ops %s ===' % p.replace(ROOT + '/', ''))
            print(m.group(0))
            print()
            break

