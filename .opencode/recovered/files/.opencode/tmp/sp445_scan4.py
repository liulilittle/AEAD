#!/usr/bin/env python3
# SP445d: extract AEAD_CPU_ARCH_* macro block from aead_cpu.c.
import io, os, re
ROOT = '/mnt/f/AEAD'

p = os.path.join(ROOT, 'src/core/aead_cpu.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

# find the #if block defining AEAD_CPU_ARCH_*
m = re.search(r'(#if.*?AEAD_CPU_ARCH_X86.*?#endif)', s, re.S)
if m:
    print('=== AEAD_CPU_ARCH_* definition block ===')
    print(m.group(1)[:2000])
else:
    # search around the first occurrence
    idx = s.find('AEAD_CPU_ARCH_X86')
    if idx >= 0:
        start = max(0, idx - 800)
        end = min(len(s), idx + 1200)
        print('=== context around AEAD_CPU_ARCH_X86 ===')
        print(s[start:end])

