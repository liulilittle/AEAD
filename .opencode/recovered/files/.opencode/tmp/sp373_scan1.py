#!/usr/bin/env python3
# SP373: audit aead_hdr_sane four-check logic against aead_hdr layout.
import io, os, re
ROOT = '/mnt/f/AEAD'
core = io.open(os.path.join(ROOT, 'src/core/aead_core.c'), encoding='utf-8', errors='replace').read()
ih = io.open(os.path.join(ROOT, 'src/core/aead_internal.h'), encoding='utf-8', errors='replace').read()
common = io.open(os.path.join(ROOT, 'include/aead/aead_common.h'), encoding='utf-8', errors='replace').read()

# hdr struct
hs = re.search(r'typedef struct aead_hdr\s*\{(.*?)\}\s*aead_hdr;', ih, re.S)
print('aead_hdr fields:')
off = 0
for line in hs.group(1).strip().splitlines():
    line = line.strip()
    m = re.match(r'(uint\d+_t)\s+(\w+);', line)
    if m:
        sz = 4 if m.group(1) == 'uint32_t' else 1
        print('  %-10s %-12s off=%d size=%d' % (m.group(1), m.group(2), off, sz))
        off += sz
print('  total size = %d' % off)
print('  static assert 16: %s' % ('hdr_is_16' in ih))

# aead_hdr_sane body
s = re.search(r'aead_hdr_sane\(const void \*ctx\)\s*\{(.*?)\n\}', core, re.S)
body = s.group(1)
print()
print('=== aead_hdr_sane checks ===')
checks = []
# 1. NULL
checks.append(('NULL', 'ctx == NULL' in body))
# 2. kind range
checks.append(('kind < COUNT', '(unsigned)h->kind >= (unsigned)AEAD_CTX_KIND_COUNT' in body))
# 3. magic
checks.append(('magic == BASE^kind', 'AEAD_HDR_MAGIC_BASE ^ (uint32_t)h->kind' in body))
# 4. abi
checks.append(('abi == ABI_VERSION', 'h->abi != (uint8_t)AEAD_ABI_VERSION' in body))
# 5. state range
checks.append(('state <= FINAL', '(unsigned)h->state <= (unsigned)AEAD_STATE_FINAL' in body))
for name, ok in checks:
    print('  %-20s %s' % (name, 'present' if ok else 'MISSING'))

# AEAD_CTX_KIND_COUNT / AEAD_STATE_FINAL values
ck = re.search(r'AEAD_CTX_KIND_COUNT\s*=\s*(\d+)', common)
st = re.search(r'AEAD_STATE_FINAL\s*=\s*(\d+)', common)
print()
print('AEAD_CTX_KIND_COUNT = %s' % ck.group(1))
print('AEAD_STATE_FINAL = %s' % st.group(1))

# check kind field can hold COUNT-1: kind is uint8_t, COUNT=19 -> ok
print('kind uint8_t holds 0..%s: %s' % (ck.group(1), int(ck.group(1)) <= 255))
print('state uint8_t holds 0..%s: %s' % (st.group(1), int(st.group(1)) <= 255))

# magic base
mb = re.search(r'#define\s+AEAD_HDR_MAGIC_BASE\s+(0x[0-9A-Fa-f]+)', ih)
print('AEAD_HDR_MAGIC_BASE = %s' % (mb.group(1) if mb else '?'))

