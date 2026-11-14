#!/usr/bin/env python3
# SP419b: locate aead_cpu_forced_get and check init interaction.
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/core/aead_cpu.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

m = re.search(r'\baead_cpu_forced_get\s*\([^)]*\)\s*\{', s)
if m:
    start = m.start()
    brace = s.index('{', start)
    depth = 0
    for i in range(brace, len(s)):
        if s[i] == '{':
            depth += 1
        elif s[i] == '}':
            depth -= 1
            if depth == 0:
                end = i + 1
                break
    print('=== aead_cpu_forced_get ===')
    print(s[start:end])
else:
    print('aead_cpu_forced_get not found in aead_cpu.c')

# also check g_forced accesses
print()
print('=== g_forced accesses ===')
for m in re.finditer(r'g_forced', s):
    line = s[:m.start()].count('\n') + 1
    ctx = s.split('\n')[line - 1].strip()
    print('  :%-5d %s' % (line, ctx[:80]))

