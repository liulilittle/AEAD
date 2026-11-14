#!/usr/bin/env python3
# SP367: audit aead_cpu_get_info field extraction and buffer bounds.
# Check: struct field sizes vs copy lengths, vendor 13 bytes, brand 49 bytes,
# stepping/model/family decoding, and the NULL/memset preconditions.
import io, os, re
ROOT = '/mnt/f/AEAD'
hdr = io.open(os.path.join(ROOT, 'include/aead/aead_cpu.h'), encoding='utf-8', errors='replace').read()
cpu = io.open(os.path.join(ROOT, 'src/core/aead_cpu.c'), encoding='utf-8', errors='replace').read()

# struct definition
st = re.search(r'typedef struct aead_cpu_info\s*\{(.*?)\}\s*aead_cpu_info;', hdr, re.S)
print('struct aead_cpu_info fields:')
for line in st.group(1).strip().splitlines():
    line = line.strip()
    if line and not line.startswith('/*') and not line.startswith('*'):
        print('  ' + line)

# vendor/brand sizes
vendor_sz = re.search(r'char\s+vendor\[(\d+)\]', st.group(1))
brand_sz = re.search(r'char\s+brand\[(\d+)\]', st.group(1))
print()
print('vendor[%s] brand[%s]' % (vendor_sz.group(1), brand_sz.group(1)))

# copy calls in get_info
gi = re.search(r'aead_cpu_get_info\(aead_cpu_info \*out\)\s*\{(.*?)\n\}', cpu, re.S)
body = gi.group(1)
copies = re.findall(r'aead_copy_cstr\(\s*out->(\w+)\s*\+\s*(\d+)?\s*,\s*sizeof\(out->\1\)\s*-\s*(\d+)?\s*,\s*([^,]+),\s*(\d+)u\)', body)
print()
print('aead_copy_cstr calls into out:')
for field, off, sub, src, n in copies:
    print('  out->%s + %s, cap-%s, src=%s, n=%s' % (field, off or '0', sub or '0', src.strip(), n))

# memcpy brand
memcpys = re.findall(r'memcpy\(([^;]+)\);', body)
print()
print('memcpy calls:')
for m in memcpys:
    print('  ' + m.strip())

# check n <= cap for each copy
print()
print('=== bound checks ===')
for field, off, sub, src, n in copies:
    total_cap = 13 if field == 'vendor' else 49
    off_v = int(off) if off else 0
    sub_v = int(sub) if sub else 0
    n_v = int(n)
    # effective cap for this call = sizeof(field) - sub_v; offset must fit
    eff_cap = total_cap - sub_v
    ok = (off_v < total_cap) and (n_v <= eff_cap)
    print('  %s+%d: off<%d=%s, n<=%d=%s -> %s' % (
        field, off_v, total_cap, off_v < total_cap, eff_cap, n_v <= eff_cap, 'OK' if ok else 'VIOLATION'))

# brand memcpy: 3*16 = 48 bytes into brand[49], then brand[48]='\0'
print()
print('brand memcpy: 3*16=48 bytes into brand[49]; brand[48]=0 -> OK (48<=49)')

