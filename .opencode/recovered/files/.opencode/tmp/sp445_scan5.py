#!/usr/bin/env python3
# SP445e: verify all detect_* functions exist + arch macro definitions.
import io, os, re
ROOT = '/mnt/f/AEAD'

p = os.path.join(ROOT, 'src/core/aead_cpu.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

# find all arch macro definitions
print('=== AEAD_CPU_ARCH_* definitions ===')
for mm in re.finditer(r'#\s*define\s+AEAD_CPU_ARCH_(\w+)\s+1', s):
    # find the enclosing #if condition (walk back)
    idx = mm.start()
    # find the #if before this
    lines = s[:idx].splitlines()
    cond = None
    for j in range(len(lines) - 1, max(0, len(lines) - 15), -1):
        if lines[j].strip().startswith('#if'):
            cond = lines[j].strip()
            break
    print('  AEAD_CPU_ARCH_%-10s <- %s' % (mm.group(1), cond))

# find all detect_* functions
print()
print('=== detect_* functions ===')
for mm in re.finditer(r'\bstatic\s+void\s+(aead_detect_\w+)\s*\([^)]*\)\s*\{', s):
    print('  %s' % mm.group(1))

# verify each branch target exists
print()
print('=== branch target check ===')
targets = re.findall(r'aead_detect_(\w+)\(features\)', s)
for t in set(targets):
    found = re.search(r'\baead_detect_%s\s*\(' % t, s)
    print('  aead_detect_%s: %s' % (t, 'FOUND' if found else 'MISSING'))

