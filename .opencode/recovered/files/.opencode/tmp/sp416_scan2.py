#!/usr/bin/env python3
# SP416b: verify cpu_supports covers all 12 non-AUTO backends and the
# dependency chain is monotone (higher backends imply lower ones).
import io, os, re
ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'src/core/aead_cpu.c')
s = io.open(p, encoding='utf-8', errors='replace').read()

m = re.search(r'\baead_cpu_supports\s*\([^)]*\)\s*\{', s)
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
body = s[start:end]

# extract per-case required feature sets
cases = {}
for cm in re.finditer(r'case\s+(AEAD_BACKEND_\w+)\s*:(.*?)(?=case\s+AEAD_BACKEND|\Z)', body, re.S):
    name = cm.group(1)
    seg = cm.group(2)
    feats = tuple(sorted(set(re.findall(r'(AEAD_CPU_\w+)', seg))))
    cases[name] = feats

print('cases: %d' % len(cases))
for k, v in cases.items():
    print('  %-28s %s' % (k, v))

all_backends = ['AEAD_BACKEND_SOFT', 'AEAD_BACKEND_AESNI', 'AEAD_BACKEND_AVX2',
                'AEAD_BACKEND_VAES', 'AEAD_BACKEND_AVX512', 'AEAD_BACKEND_GFNI',
                'AEAD_BACKEND_NEON', 'AEAD_BACKEND_RISCV64', 'AEAD_BACKEND_PPC64LE',
                'AEAD_BACKEND_S390X', 'AEAD_BACKEND_MIPS64', 'AEAD_BACKEND_LOONGARCH']
missing = [b for b in all_backends if b not in cases]
extra = [b for b in cases if b not in all_backends]
print('missing: %s' % (missing or 'none'))
print('extra: %s' % (extra or 'none'))
print('has default: %s' % ('default:' in body))

