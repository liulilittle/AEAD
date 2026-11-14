#!/usr/bin/env python3
# SP444d: find g_use_counts declaration + use_counts accessor.
import io, os, re
ROOT = '/mnt/f/AEAD'

p = os.path.join(ROOT, 'src/core/aead_backend_hooks.c')
s = io.open(p, encoding='utf-8', errors='replace').read()
for mm in re.finditer(r'g_use_counts[^\n]*', s):
    print('hooks: %s' % mm.group(0).strip())

# accessor
for hp in ['src/core/aead_cpu.h', 'include/aead/aead_cpu.h', 'src/core/aead_api_internal.h']:
    fp = os.path.join(ROOT, hp)
    if not os.path.exists(fp):
        continue
    hs = io.open(fp, encoding='utf-8', errors='replace').read()
    for mm in re.finditer(r'aead_backend_use_counts[^\n]*', hs):
        print('%s: %s' % (hp, mm.group(0).strip()))
    for mm in re.finditer(r'g_use_counts[^\n]*', hs):
        print('%s: %s' % (hp, mm.group(0).strip()))

# full accessor body
p2 = os.path.join(ROOT, 'src/core/aead_backend_hooks.c')
s2 = io.open(p2, encoding='utf-8', errors='replace').read()
m = re.search(r'\baead_backend_use_counts\s*\([^)]*\)\s*\{', s2)
if m:
    start = m.start()
    brace = s2.index('{', start)
    depth = 0
    for i in range(brace, len(s2)):
        if s2[i] == '{':
            depth += 1
        elif s2[i] == '}':
            depth -= 1
            if depth == 0:
                end = i + 1
                break
    print()
    print('=== aead_backend_use_counts ===')
    print(s2[start:end])

