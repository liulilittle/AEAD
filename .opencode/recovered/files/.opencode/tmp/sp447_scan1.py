#!/usr/bin/env python3
# SP447: extract aead_ct_memcmp + aead_ct_is_zero_u32 + any other ct_* functions.
import io, os, re
ROOT = '/mnt/f/AEAD'

p = os.path.join(ROOT, 'src/core/aead_core.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

for fn in ['aead_ct_memcmp', 'aead_ct_is_zero_u32', 'aead_ct_eq_u8',
           'aead_ct_select_u8', 'aead_ct_copy_if']:
    m = re.search(r'\b%s\s*\([^)]*\)\s*\{' % fn, s)
    if m:
        start = m.start()
        brace = s.index('{', start)
        depth = 0
        for i in range(brace, len(s)):
            if s[i] == '{':
                depth += 1
            elif s[i] == '}':
                depth -= 1
                if depth == 0:
                    end = i + 1
                    break
        body = s[start:end]
        print('=== %s (%d lines) ===' % (fn, body.count('\n') + 1))
        print(body[:1500])
        print()
    else:
        print('=== %s NOT FOUND in aead_core.c ===' % fn)

# search all ct_ functions across src/
print('=== all aead_ct_* definitions ===')
for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    dirs[:] = [d for d in dirs if d not in {'.opencode', 'build', '.git'}]
    for f in files:
        if not f.endswith('.c'):
            continue
        fp = os.path.join(root, f)
        fs = io.open(fp, encoding='utf-8', errors='replace').read()
        for mm in re.finditer(r'^(?:static\s+)?(?:int|unsigned|uint\d+_t|void|size_t)\s+(aead_ct_\w+)\s*\([^)]*\)\s*\{', fs, re.M):
            print('  %s: %s' % (fp.replace(ROOT + '/', ''), mm.group(1)))

