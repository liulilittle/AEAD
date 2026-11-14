#!/usr/bin/env python3
# SP385: locate aead_wipe128_t definition and audit ct_memcmp/tag_equal.
import io, os, re
ROOT = '/mnt/f/AEAD'

# find aead_wipe128_t definition
for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    for f in files:
        if not f.endswith(('.c', '.h')):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        m = re.search(r'(?:typedef\s+)?(?:union|struct)\s+\w*\s*\{[^}]*\}\s*aead_wipe128_t\s*;', s, re.S)
        if not m:
            m = re.search(r'typedef[^;]*\baead_wipe128_t\s*;', s, re.S)
        if m:
            print('aead_wipe128_t defined in %s:' % p.replace(ROOT + '/', ''))
            print('  ' + ' '.join(m.group(0).split()))
            break

# ct_memcmp and tag_equal in aead_core.c / aead_common.c
for rel in ['src/core/aead_core.c', 'src/aead/aead_common.c']:
    p = os.path.join(ROOT, rel)
    if not os.path.exists(p):
        continue
    s = io.open(p, encoding='utf-8', errors='replace').read()
    for fn in ['aead_ct_memcmp', 'aead_tag_equal']:
        m = re.search(r'\b%s\s*\([^)]*\)\s*\{' % fn, s)
        if m:
            start = m.start()
            brace = s.index('{', start)
            depth = 0
            end = brace
            for i in range(brace, len(s)):
                if s[i] == '{':
                    depth += 1
                elif s[i] == '}':
                    depth -= 1
                    if depth == 0:
                        end = i + 1
                        break
            body = s[start:end]
            print()
            print('=== %s (%s) ===' % (fn, rel))
            print(body)

