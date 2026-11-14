#!/usr/bin/env python3
# SP364: audit g_backend_tables (x86-64 branch) + ops ghash slots.
import io, os, re
ROOT = '/mnt/f/AEAD'
disp = io.open(os.path.join(ROOT, 'src/core/aead_dispatch.c'), encoding='utf-8', errors='replace').read()
hdr = io.open(os.path.join(ROOT, 'include/aead/aead_common.h'), encoding='utf-8', errors='replace').read()

eb = re.search(r'typedef enum aead_backend\s*\{(.*?)\}\s*aead_backend;', hdr, re.S)
enum = re.findall(r'(AEAD_BACKEND_\w+)\s*=\s*(-?\d+)', eb.group(1))
print('enum order: %s' % [n for n, v in enum])

# extract the x86-64 branch of g_backend_tables: take entries between
# '#if defined(AEAD_ARCH_X86_64)' and the '#else' NULL block.
tb = re.search(r'g_backend_tables\[AEAD_BACKEND_TABLE_LEN\]\s*=\s*\{(.*?)\n\};', disp, re.S)
body = tb.group(1)
# remove the #else NULL block: from '#else' to '#endif'
body_x86 = re.sub(r'#else.*?#endif', '', body, flags=re.S)
# now extract entries
entries = re.findall(r'(&\w+|AEAD_\w+_TABLE|NULL)\s*,?\s*(?:/\*([^*]*)\*/)?', body_x86)
print('x86-64 table entries (%d):' % len(entries))
for i, (sym, comment) in enumerate(entries):
    print('  [%2d] %-24s %s' % (i, sym, (comment or '').strip()))

# ops structs: use field-name based extraction
print()
print('=== ops structs (ghash slot) ===')
pat = re.compile(r'const aead_backend_ops\s+(\w+)\s*=\s*\{(.*?)\n\};', re.S)
for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    for f in files:
        if not f.endswith(('.c', '.h')):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for m in pat.finditer(s):
            name, body2 = m.group(1), m.group(2)
            ghash = re.search(r'\.ghash\s*=\s*(\w+|NULL)', body2)
            aes = re.search(r'\.aes_encrypt_block\s*=\s*(\w+|NULL)', body2)
            fused = re.search(r'\.gcm_fused\s*=\s*(\w+|NULL)', body2)
            print('  %-24s aes=%-22s ghash=%-22s fused=%s' % (
                name,
                aes.group(1) if aes else '?',
                ghash.group(1) if ghash else '?',
                fused.group(1) if fused else '?'))

