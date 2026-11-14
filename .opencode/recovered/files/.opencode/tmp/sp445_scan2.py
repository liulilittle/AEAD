#!/usr/bin/env python3
# SP445b: verify detect branch conditions + AEAD_CPU_ARCH_* macros.
import io, os, re
ROOT = '/mnt/f/AEAD'

p = os.path.join(ROOT, 'src/core/aead_cpu.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

# extract branch conditions
m = re.search(r'\baead_cpu_detect\s*\([^)]*\)\s*\{(.*?)\n\}', s, re.S)
body = m.group(1)
conds = re.findall(r'#if\s+(.+)|#elif\s+(.+)', body)
print('=== branch conditions ===')
for a, b in conds:
    print('  %s' % (a or b).strip())

# AEAD_CPU_ARCH_* definitions
print()
print('=== AEAD_CPU_ARCH_* macros ===')
for mm in re.finditer(r'#define\s+AEAD_CPU_ARCH_(\w+)\s+([^\n]+)', s):
    print('  AEAD_CPU_ARCH_%s = %s' % (mm.group(1), mm.group(2).strip()))

# search in headers too
for hp in ['include/aead/aead_cpu.h', 'src/core/aead_internal.h', 'src/core/aead_api_internal.h']:
    fp = os.path.join(ROOT, hp)
    if not os.path.exists(fp):
        continue
    hs = io.open(fp, encoding='utf-8', errors='replace').read()
    for mm in re.finditer(r'#define\s+AEAD_CPU_ARCH_(\w+)\s+([^\n]+)', hs):
        print('  %s: AEAD_CPU_ARCH_%s = %s' % (hp, mm.group(1), mm.group(2).strip()))

# check for duplicate/conflicting conditions
print()
print('=== condition analysis ===')
# ARM64: __aarch64__ || _M_ARM64 -> aead_detect_arm
# ARM32: __arm__ -> aead_detect_arm32
# AEAD_CPU_ARCH_ARM -> aead_detect_arm (redundant with __aarch64__?)
print('ARM64 branch: __aarch64__ || _M_ARM64 -> aead_detect_arm')
print('ARM32 branch: __arm__ -> aead_detect_arm32')
print('AEAD_CPU_ARCH_ARM branch: -> aead_detect_arm (may be redundant)')
print()
print('Order matters: #if x86 first, then ARM64, ARM32, ARM, ...')
print('AEAD_CPU_ARCH_ARM after __arm__ means it only fires if __arm__ undefined')

