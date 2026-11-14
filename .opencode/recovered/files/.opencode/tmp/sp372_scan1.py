#!/usr/bin/env python3
# SP372: audit aead_version.c consistency with headers.
# 1. size table: every AEAD_CTX_KIND_* has an entry with the matching BYTES macro
# 2. aead_features: every AEAD_FEATURE_* bit is set or intentionally conditional
# 3. ABI check: compares runtime abi_version to AEAD_ABI_VERSION macro
import io, os, re
ROOT = '/mnt/f/AEAD'
v = io.open(os.path.join(ROOT, 'src/core/aead_version.c'), encoding='utf-8', errors='replace').read()
hdr = io.open(os.path.join(ROOT, 'include/aead/aead_common.h'), encoding='utf-8', errors='replace').read()
ver = io.open(os.path.join(ROOT, 'include/aead/aead_version.h'), encoding='utf-8', errors='replace').read()

# 1. ctx kinds
ck = re.search(r'typedef enum aead_ctx_kind\s*\{(.*?)\}\s*aead_ctx_kind;', hdr, re.S)
kinds = re.findall(r'(AEAD_CTX_KIND_\w+)\s*=\s*(\d+)', ck.group(1))
print('ctx kinds (%d):' % len(kinds))
for n, v2 in kinds:
    print('  %-28s = %s' % (n, v2))

# size table entries
st = re.search(r'aead_size_table_ok.*?table\[\]\s*=\s*\{(.*?)\};', v, re.S)
entries = re.findall(r'\{\s*(AEAD_CTX_KIND_\w+),\s*(AEAD_\w+_BYTES)\s*\}', st.group(1))
print()
print('size table entries: %d' % len(entries))
table_kinds = [k for k, b in entries]
real_kinds = [n for n, v2 in kinds if not n.endswith('_COUNT')]
missing = [n for n in real_kinds if n not in table_kinds]
extra = [k for k in table_kinds if k not in real_kinds]
print('kinds missing from size table: %s' % missing)
print('extra in size table: %s' % extra)

# 2. feature bits
fb = re.findall(r'#define\s+(AEAD_FEATURE_\w+)\s+(0x[0-9A-Fa-f]+)', ver)
print()
print('feature bits (%d):' % len(fb))
for n, v2 in fb:
    print('  %-24s = %s' % (n, v2))
feats = re.findall(r'f \|= \(uint32_t\)(AEAD_FEATURE_\w+);', v)
print()
print('features set in aead_features(): %d' % len(feats))
fset = [n for n, v2 in fb if not n.endswith('_SIMD')]
missing_f = [n for n in fset if n not in feats]
print('unconditionally-defined features not set: %s' % missing_f)
print('SIMD conditional: %s' % ('AEAD_FEATURE_SIMD' in v and 'aead_backend_has_table' in v))

# 3. ABI check
print()
abi = re.search(r'aead_check_abi\(void\)\s*\{(.*?)\n\}', v, re.S)
abody = abi.group(1)
print('ABI check compares abi_version: %s' % ('aead_abi_version()' in abody))
print('ABI check compares sizeof(aead_hdr): %s' % ('sizeof(aead_hdr)' in abody))
print('ABI check compares size table: %s' % ('aead_size_table_ok()' in abody))
print('ABI macro: %s' % re.search(r'#define\s+AEAD_ABI_VERSION\s+(\w+)', ver).group(1) if re.search(r'#define\s+AEAD_ABI_VERSION\s+(\w+)', ver) else '?')

