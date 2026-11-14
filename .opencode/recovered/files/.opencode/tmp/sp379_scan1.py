#!/usr/bin/env python3
# SP379: audit aead_hdr_init field initialisation and aead_hdr_valid checks.
import io, os, re
ROOT = '/mnt/f/AEAD'
ih = io.open(os.path.join(ROOT, 'src/core/aead_internal.h'), encoding='utf-8', errors='replace').read()
common = io.open(os.path.join(ROOT, 'include/aead/aead_common.h'), encoding='utf-8', errors='replace').read()

# hdr struct fields
hs = re.search(r'typedef struct aead_hdr\s*\{(.*?)\}\s*aead_hdr;', ih, re.S)
fields = re.findall(r'uint(?:8|32)_t\s+(\w+);', hs.group(1))
print('aead_hdr fields: %s' % fields)

# hdr_init body
hi = re.search(r'aead_hdr_init\(void \*ctx, aead_ctx_kind kind,\s*'
               r'aead_cipher cipher, aead_backend backend,\s*'
               r'uint8_t rounds, uint8_t key_len,\s*'
               r'uint8_t flags\)\s*\{(.*?)\n\}', ih, re.S)
body = hi.group(1)
print()
print('=== aead_hdr_init field writes ===')
written = re.findall(r'h->(\w+)\s*=', body)
print('fields written: %s' % written)
missing = [f for f in fields if f not in written]
print('fields NOT written: %s' % missing)

# check each assignment
checks = {
    'magic': 'AEAD_HDR_MAGIC_BASE ^ (uint32_t)kind',
    'abi': '(uint8_t)AEAD_ABI_VERSION',
    'kind': '(uint8_t)kind',
    'state': '(uint8_t)AEAD_STATE_READY',
    'flags': 'flags',
    'cipher': '(uint8_t)cipher',
    'backend': '(uint8_t)backend',
    'rounds': 'rounds',
    'key_len': 'key_len',
    'reserved': '0u',
}
print()
for f, expr in checks.items():
    print('  %-10s <- %-40s %s' % (f, expr, 'OK' if expr in body else 'MISSING'))

# hdr_valid checks
hv = re.search(r'aead_hdr_valid\(const void \*ctx, aead_ctx_kind kind\)\s*\{(.*?)\n\}', ih, re.S)
vbody = hv.group(1)
print()
print('=== aead_hdr_valid ===')
print('NULL check: %s' % ('ctx == NULL' in vbody))
print('magic check: %s' % ('AEAD_HDR_MAGIC_BASE ^ (uint32_t)kind' in vbody))
print('abi check: %s' % ('AEAD_ABI_VERSION' in vbody))
print('kind check: %s' % ('h->kind == (uint8_t)kind' in vbody))

# AEAD_STATE_READY value
sr = re.search(r'AEAD_STATE_READY\s*=\s*(\d+)', common)
print()
print('AEAD_STATE_READY = %s' % (sr.group(1) if sr else '?'))
# state enum
st = re.search(r'typedef enum aead_state\s*\{(.*?)\}\s*aead_state;', common, re.S)
print('aead_state enum: %s' % re.findall(r'(AEAD_STATE_\w+)\s*=\s*(\d+)', st.group(1)))

