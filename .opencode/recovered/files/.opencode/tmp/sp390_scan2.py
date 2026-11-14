#!/usr/bin/env python3
# SP390: verify aead_hdr_sane state bound semantics and enum ranges.
import io, os, re
ROOT = '/mnt/f/AEAD'
s = io.open(os.path.join(ROOT, 'src/core/aead_internal.h'), encoding='utf-8', errors='replace').read()

# find aead_state enum
m = re.search(r'typedef\s+enum[^{]*\{[^}]*\}\s*aead_state\s*;', s, re.S)
if m:
    print('=== aead_state enum ===')
    print(m.group(0))
    body = m.group(0)
    vals = re.findall(r'(AEAD_STATE_\w+)\s*=\s*(\d+)', body)
    print('  explicit values: %s' % vals)
    # compute implicit
    cur = 0
    for name, val in re.findall(r'(AEAD_STATE_\w+)(?:\s*=\s*(\d+))?', body):
        if val:
            cur = int(val)
        print('  %s = %d' % (name, cur))
        cur += 1
    print()

# aead_ctx_kind enum
m2 = re.search(r'typedef\s+enum[^{]*\{[^}]*\}\s*aead_ctx_kind\s*;', s, re.S)
if m2:
    print('=== aead_ctx_kind enum ===')
    body2 = m2.group(0)
    cur = 0
    for name, val in re.findall(r'(AEAD_CTX_KIND_\w+)(?:\s*=\s*(\d+))?', body2):
        if val:
            cur = int(val)
        print('  %s = %d' % (name, cur))
        cur += 1

print()
print('=== state bound analysis ===')
print('  sane requires state <= AEAD_STATE_FINAL')
print('  if AEAD_STATE_FINAL is the last enumerator, all valid states pass')
print('  any state > FINAL (corrupted) is rejected')

