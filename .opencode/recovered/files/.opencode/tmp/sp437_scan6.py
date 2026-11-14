#!/usr/bin/env python3
# SP437f: precise g_backend_tables slot count (preprocessor-aware).
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/core/aead_dispatch.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

m = re.search(r'g_backend_tables\[AEAD_BACKEND_TABLE_LEN\]\s*=\s*\{(.*?)\};', s, re.S)
block = m.group(1)

# strip comments
block = re.sub(r'/\*.*?\*/', '', block, flags=re.S)
block = re.sub(r'//[^\n]*', '', block)

# resolve #if defined(AEAD_ARCH_X86_64) ... #else ... #endif
# We are on x86_64 (WSL), so take the #if branch
def resolve(pp_block, arch_x86=True):
    out = []
    lines = pp_block.split('\n')
    in_if = False
    in_else = False
    take = True
    for line in lines:
        st = line.strip()
        if st.startswith('#if'):
            in_if = True
            take = arch_x86
            continue
        if st.startswith('#else') and in_if:
            in_else = True
            take = not arch_x86
            continue
        if st.startswith('#endif') and in_if:
            in_if = False
            in_else = False
            take = True
            continue
        if take:
            out.append(line)
    return '\n'.join(out)

resolved = resolve(block, arch_x86=True)
entries = [e.strip() for e in resolved.split(',') if e.strip()]
print('=== resolved (x86_64) entries (%d) ===' % len(entries))
for i, e in enumerate(entries):
    print('%2d. %s' % (i, e))

print()
print('TABLE_LEN = 13')
print('resolved entries = %d' % len(entries))
if len(entries) == 13:
    print('MATCH: 13 entries == TABLE_LEN 13')
else:
    print('MISMATCH: %d != 13' % len(entries))

# also resolve for non-x86
resolved2 = resolve(block, arch_x86=False)
entries2 = [e.strip() for e in resolved2.split(',') if e.strip()]
print()
print('=== resolved (non-x86) entries (%d) ===' % len(entries2))
for i, e in enumerate(entries2):
    print('%2d. %s' % (i, e))
print('MATCH: %s' % (len(entries2) == 13))

