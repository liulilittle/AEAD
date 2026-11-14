#!/usr/bin/env python3
# SP402: locate aead_cipher_name / aead_mode_name definitions and enumerate
# switch cases + default behaviour.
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

for fn in ['aead_cipher_name', 'aead_mode_name']:
    for root, dirs, files in os.walk(src_dir):
        for f in files:
            if not f.endswith('.c'):
                continue
            p = os.path.join(root, f)
            s = io.open(p, encoding='utf-8', errors='replace').read()
            m = re.search(r'\b%s\s*\([^)]*\)\s*\{' % fn, s)
            if m:
                body = extract(s, m.start())
                print('=== %s %s ===' % (fn, p.replace(ROOT + '/', '')))
                print(body)
                print()
                cases = re.findall(r'case\s+(AEAD_\w+)\s*:', body)
                print('  cases: %d' % len(cases))
                print('  has default: %s' % ('default:' in body))
                print()
                break

