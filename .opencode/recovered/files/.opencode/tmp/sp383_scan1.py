#!/usr/bin/env python3
# SP383: map every clear/cleanup function to the context kind it clears,
# and check the mapping is complete (every non-FREE kind has a clear path).
import io, os, re
ROOT = '/mnt/f/AEAD'
common = io.open(os.path.join(ROOT, 'include/aead/aead_common.h'), encoding='utf-8', errors='replace').read()

# ctx kinds
ck = re.search(r'typedef enum aead_ctx_kind\s*\{(.*?)\}\s*aead_ctx_kind;', common, re.S)
kinds = [n for n, v in re.findall(r'(AEAD_CTX_KIND_\w+)\s*=\s*(\d+)', ck.group(1)) if not n.endswith('_COUNT')]
print('ctx kinds (%d): %s' % (len(kinds), kinds))

# find clear functions and the kind they reference
clear_map = {}
for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    for f in files:
        if not f.endswith('.c'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'\b(\w*clear\w*|\w*_clear)\s*\([^)]*\)\s*\{(.*?)\n\}', s, re.S):
            fn, body = m.group(1), m.group(2)
            if 'aead_secure_zero' not in body:
                continue
            # find kind references in the body
            refs = re.findall(r'(AEAD_CTX_KIND_\w+)', body)
            rel = p.replace(ROOT + '/', '')
            clear_map.setdefault(fn, []).append((rel, refs))
print()
print('clear functions with kind references:')
for fn in sorted(clear_map):
    for rel, refs in clear_map[fn]:
        print('  %-28s %-32s refs=%s' % (fn, rel, refs))

# which kinds appear in any clear function
all_refs = set()
for fn in clear_map:
    for rel, refs in clear_map[fn]:
        for r in refs:
            if not r.endswith('_COUNT') and r != 'AEAD_CTX_KIND_FREE':
                all_refs.add(r)
print()
print('kinds referenced in clear functions (%d): %s' % (len(all_refs), sorted(all_refs)))
missing = [k for k in kinds if k not in all_refs and k != 'AEAD_CTX_KIND_FREE']
print('kinds NOT referenced in any clear function: %s' % missing)

