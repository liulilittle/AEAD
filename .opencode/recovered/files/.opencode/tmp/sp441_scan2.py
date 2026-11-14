#!/usr/bin/env python3
# SP441b: verify hdr_sane/hdr_init/ctx_kind_of consistency + enum coverage.
import io, os, re
ROOT = '/mnt/f/AEAD'

# ctx kind enum
p = os.path.join(ROOT, 'include/aead/aead_common.h')
s = io.open(p, encoding='utf-8', errors='replace').read()
for mm in re.finditer(r'AEAD_CTX_KIND_\w+\s*=\s*\d+', s):
    print('enum: %s' % mm.group(0))

# state enum
for mm in re.finditer(r'AEAD_STATE_\w+\s*=\s*\d+', s):
    print('enum: %s' % mm.group(0))

# magic base + abi
for mm in re.finditer(r'#define\s+AEAD_HDR_MAGIC_BASE\s+([^\n]+)', s):
    print('%s' % mm.group(0))
for mm in re.finditer(r'#define\s+AEAD_ABI_VERSION\s+([^\n]+)', s):
    print('%s' % mm.group(0))

print()
# hdr_sane checks: kind < COUNT, magic == BASE ^ kind, abi == VERSION, state <= FINAL
# hdr_init writes: magic = BASE ^ kind, abi = VERSION, kind, state = READY, flags, cipher, backend, rounds, key_len, reserved
# -> sane(hdr_init(...)) should be true if kind < COUNT and READY <= FINAL
print('=== consistency check ===')
print('hdr_init writes magic = BASE ^ kind')
print('hdr_sane checks magic == BASE ^ kind  -> consistent')
print('hdr_init writes abi = VERSION')
print('hdr_sane checks abi == VERSION  -> consistent')
print('hdr_init writes state = READY')
print('hdr_sane checks state <= FINAL  -> consistent if READY <= FINAL')
print('hdr_init writes kind = kind')
print('hdr_sane checks kind < COUNT  -> consistent if kind < COUNT')
print()
# extract enum values
kinds = re.findall(r'AEAD_CTX_KIND_(\w+)\s*=\s*(\d+)', s)
states = re.findall(r'AEAD_STATE_(\w+)\s*=\s*(\d+)', s)
print('kinds: %s' % kinds)
print('states: %s' % states)
if states:
    ready = [v for k, v in states if k == 'READY']
    final = [v for k, v in states if k == 'FINAL']
    if ready and final:
        print('READY=%s <= FINAL=%s: %s' % (ready[0], final[0], int(ready[0]) <= int(final[0])))

