#!/usr/bin/env python3
# SP374: audit aead_ctx_bytes / aead_ctx_align table bounds and uint16_t fit.
import io, os, re
ROOT = '/mnt/f/AEAD'
core = io.open(os.path.join(ROOT, 'src/core/aead_core.c'), encoding='utf-8', errors='replace').read()
common = io.open(os.path.join(ROOT, 'include/aead/aead_common.h'), encoding='utf-8', errors='replace').read()
ih = io.open(os.path.join(ROOT, 'src/core/aead_internal.h'), encoding='utf-8', errors='replace').read()

# table entries
tb = re.search(r'aead_ctx_bytes_table\[AEAD_CTX_KIND_COUNT\]\s*=\s*\{(.*?)\};', core, re.S)
entries = re.findall(r'^(?:\s*(\d+)u?|\(uint16_t\)(AEAD_\w+)\s*,?\s*(?:/\*(\w+)\*/)?)', tb.group(1), re.M)
# simpler: parse each line
lines = [l.strip() for l in tb.group(1).strip().splitlines() if l.strip()]
kinds = []
for line in lines:
    m = re.search(r'/\*\s*(\w+)\s*\*/', line)
    val = re.search(r'(\(uint16_t\)\w+|\d+u?)', line)
    kinds.append((m.group(1) if m else '?', val.group(1) if val else '?'))
print('table entries: %d' % len(kinds))
for name, val in kinds:
    print('  %-12s = %s' % (name, val))

# check: entry count == AEAD_CTX_KIND_COUNT
cb = re.search(r'AEAD_CTX_KIND_COUNT\s*=\s*(\d+)', common)
count = int(cb.group(1))
print()
print('AEAD_CTX_KIND_COUNT = %d, table entries = %d, match = %s' % (count, len(kinds), len(kinds) == count))

# check: every BYTES macro fits in uint16_t (<= 65535)
# find the actual values from headers
bytes_defs = {}
for root, dirs, files in os.walk(os.path.join(ROOT, 'include')):
    for f in files:
        if not f.endswith('.h'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'#define\s+(AEAD_\w+_BYTES)\s+(\d+)u?', s):
            bytes_defs[m.group(1)] = int(m.group(2))
        for m in re.finditer(r'#define\s+(AEAD_\w+_BYTES)\s+\(AEAD_\w+\s*\*\s*(\d+)\)', s):
            bytes_defs[m.group(1)] = None  # computed
print()
print('=== uint16_t fit check ===')
bad = []
for name, val in kinds:
    if val.startswith('(uint16_t)AEAD_'):
        macro = val[len('(uint16_t)'):]
        v = bytes_defs.get(macro)
        if v is None:
            print('  %-12s %-30s (computed, not verified)' % (name, macro))
            continue
        ok = v <= 65535
        if not ok:
            bad.append((name, macro, v))
        print('  %-12s %-30s = %-6d %s' % (name, macro, v, 'OK' if ok else 'OVERFLOW'))
print()
print('overflows: %d' % len(bad))

# check aead_ctx_bytes guard
cb_body = re.search(r'aead_ctx_bytes\(aead_ctx_kind kind\)\s*\{(.*?)\n\}', core, re.S)
cb_ok = 'k >= (unsigned)AEAD_CTX_KIND_COUNT' in cb_body.group(1)
print()
print('aead_ctx_bytes guard (k >= COUNT -> 0): %s' % cb_ok)

# check aead_ctx_align guard
ca_body = re.search(r'aead_ctx_align\(aead_ctx_kind kind\)\s*\{(.*?)\n\}', core, re.S)
ca_body = ca_body.group(1)
print('aead_ctx_align guard FREE: %s' % ('AEAD_CTX_KIND_FREE' in ca_body))
print('aead_ctx_align guard COUNT: %s' % ('AEAD_CTX_KIND_COUNT' in ca_body))
print('aead_ctx_align returns 64: %s' % ('return 64u' in ca_body))

