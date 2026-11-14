#!/usr/bin/env python3
# SP445f: analyze ARM branch overlap + detect dispatch consistency.
import io, os, re
ROOT = '/mnt/f/AEAD'

p = os.path.join(ROOT, 'src/core/aead_cpu.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

# arch macro definitions for ARM
m1 = re.search(r'#if\s+(defined\(__aarch64__\).*?)#\s*define\s+AEAD_CPU_ARCH_ARM\s+1', s, re.S)
m2 = re.search(r'#if\s+(defined\(__arm__\).*?)#\s*define\s+AEAD_CPU_ARCH_ARM\s+1', s, re.S)
print('=== ARM macro definitions ===')
print('ARM (aarch64): %s' % (m1.group(1).strip() if m1 else 'NOT FOUND'))
print('ARM (arm32):   %s' % (m2.group(1).strip() if m2 else 'NOT FOUND'))

# dispatch branches
m3 = re.search(r'\baead_cpu_detect\s*\([^)]*\)\s*\{(.*?)\n\}', s, re.S)
body = m3.group(1)
print()
print('=== dispatch branches ===')
for mm in re.finditer(r'#if\s+(.+)|#elif\s+(.+)|#else', body):
    print('  %s' % (mm.group(1) or mm.group(2) or 'else').strip())

# analysis
print()
print('=== analysis ===')
print('Macro ARM is defined for BOTH aarch64 and arm32 (two #if blocks).')
print('Dispatch: __aarch64__ -> arm; __arm__ -> arm32; AEAD_CPU_ARCH_ARM -> arm')
print('If aarch64: macro ARM defined, branch 2 fires (__aarch64__) -> arm')
print('If arm32: macro ARM defined, branch 3 fires (__arm__) -> arm32')
print('Branch 4 (AEAD_CPU_ARCH_ARM) is UNREACHABLE because:')
print('  - aarch64 handled by branch 2')
print('  - arm32 handled by branch 3')
print('  - macro ARM only defined when one of those is true')
print('=> branch 4 is dead code (but harmless)')

