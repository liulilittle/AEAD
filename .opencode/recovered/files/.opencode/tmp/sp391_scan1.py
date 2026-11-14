#!/usr/bin/env python3
# SP391: locate aead_status_str definition and enumerate its switch cases.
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

for root, dirs, files in os.walk(src_dir):
    for f in files:
        if not f.endswith('.c'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        m = re.search(r'\baead_status_str\s*\([^)]*\)\s*\{', s)
        if m:
            body = extract(s, m.start())
            print('=== definition %s ===' % p.replace(ROOT + '/', ''))
            print(body)
            print()
            cases = re.findall(r'case\s+(AEAD_\w+)\s*:', body)
            print('cases: %d' % len(cases))
            print('  %s' % cases)
            has_default = 'default:' in body
            print('  has default: %s' % has_default)
            break

