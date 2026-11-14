#!/usr/bin/env python3
# SP423b: verify AEAD_INIT_* constants and g_init_state initial value.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/core/aead_init.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

# constants
for m in re.finditer(r'#define\s+(AEAD_INIT_\w+)\s+(\w+)', s):
    print('%s = %s' % (m.group(1), m.group(2)))

# g_init_state declaration
for m in re.finditer(r'static\s+uint32_t\s+g_init_state\s*=\s*(\w+)', s):
    print('g_init_state initial = %s' % m.group(1))

# all state transitions
print()
print('=== state transitions ===')
for m in re.finditer(r'aead_atomic_(store|cas)_u32\s*\(\s*&g_init_state\s*,\s*(\w+)\s*\)', s):
    line = s[:m.start()].count('\n') + 1
    print('  :%-5d %s %s' % (line, m.group(1), m.group(2)))

