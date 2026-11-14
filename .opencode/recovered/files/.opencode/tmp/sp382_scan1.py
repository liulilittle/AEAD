#!/usr/bin/env python3
# SP382: verify secure_zero covers the key material paths in aead_key.c
# and the context-clear functions across src/.
import io, os, re
ROOT = '/mnt/f/AEAD'
key = io.open(os.path.join(ROOT, 'src/core/aead_key.c'), encoding='utf-8', errors='replace').read()
core = io.open(os.path.join(ROOT, 'src/core/aead_core.c'), encoding='utf-8', errors='replace').read()

# aead_key.c: every function that touches key material must zero it
print('=== aead_key.c secure_zero coverage ===')
fns = re.findall(r'^(?:static\s+)?(?:[\w\s\*]+?)\s+(\w+)\s*\([^;]*\)\s*\{', key, re.M)
print('functions: %s' % fns)
for fn in fns:
    m = re.search(r'\b%s\s*\([^)]*\)\s*\{(.*?)\n\}' % re.escape(fn), key, re.S)
    if m:
        body = m.group(1)
        has = 'aead_secure_zero' in body
        print('  %-30s secure_zero=%s' % (fn, has))

# aead_key_fail specifically
print()
kf = re.search(r'aead_key_fail\(aead_key \*key_ctx, aead_status st\)\s*\{(.*?)\n\}', key, re.S)
print('aead_key_fail zeroises key_ctx: %s' % ('aead_secure_zero(key_ctx' in kf.group(1)))

# clear functions across src/
print()
print('=== clear functions with secure_zero ===')
clear_fns = []
for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    for f in files:
        if not f.endswith('.c'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'\b(\w*clear\w*|\w*cleanup\w*)\s*\([^)]*\)\s*\{(.*?)\n\}', s, re.S):
            fn, body = m.group(1), m.group(2)
            if 'aead_secure_zero' in body:
                clear_fns.append(('%s:%s' % (p.replace(ROOT + '/', ''), fn)))
print('clear/cleanup functions with secure_zero: %d' % len(clear_fns))
for c in clear_fns[:15]:
    print('  ' + c)
if len(clear_fns) > 15:
    print('  ... (%d more)' % (len(clear_fns) - 15))

