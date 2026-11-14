#!/usr/bin/env python3
# SP435b: read full aead_cpu_supports + aead_cpu_init tail + aead_backend_has_table.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/core/aead_cpu.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

def extract(fn):
    m = re.search(r'\b%s\s*\([^)]*\)\s*\{' % fn, s)
    if not m:
        return None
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
    return s[start:end]

# full aead_cpu_supports
print('=== aead_cpu_supports (full) ===')
print(extract('aead_cpu_supports'))

# aead_cpu_init tail (last 10 lines)
body = extract('aead_cpu_init')
print()
print('=== aead_cpu_init tail ===')
print('\n'.join(body.splitlines()[-12:]))

# aead_backend_has_table (in dispatch.c)
p2 = os.path.join(ROOT, 'src/core/aead_dispatch.c')
s2 = io.open(p2, encoding='utf-8', errors='replace').read()
m = re.search(r'\baead_backend_has_table\s*\([^)]*\)\s*\{', s2)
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
    print('=== aead_backend_has_table ===')
    print(s2[start:end])

# count backends in pick_best order
m = re.search(r'static const aead_backend order\[\]\s*=\s*\{([^}]*)\}', s, re.S)
if m:
    order = re.findall(r'AEAD_BACKEND_(\w+)', m.group(1))
    print()
    print('=== pick_best order (%d) ===' % len(order))
    for i, b in enumerate(order):
        print('%2d. %s' % (i, b))
    # compare with aead_backend enum
    p3 = os.path.join(ROOT, 'src/core/aead_internal.h')
    s3 = io.open(p3, encoding='utf-8', errors='replace').read()
    m3 = re.search(r'typedef enum\s*\{[^}]*AEAD_BACKEND_(\w+)\s*=\s*(\d+)', s3, re.S)
    print()
    print('=== enum backends ===')
    for mm in re.finditer(r'AEAD_BACKEND_(\w+)\s*=\s*(\d+)', s3):
        print('%s = %s' % (mm.group(1), mm.group(2)))

