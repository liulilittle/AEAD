#!/usr/bin/env python3
# SP368: corrected scan - per-if-block extraction (no cross-block capture).
import io, os, re
ROOT = '/mnt/f/AEAD'
hdr = io.open(os.path.join(ROOT, 'include/aead/aead_cpu.h'), encoding='utf-8', errors='replace').read()
cpu = io.open(os.path.join(ROOT, 'src/core/aead_cpu.c'), encoding='utf-8', errors='replace').read()

det = re.search(r'aead_detect_x86\(uint32_t \*features\)\s*\{(.*?)\n\}', cpu, re.S)
body = det.group(1)

# split into individual if-blocks
blocks = re.findall(r'if\s*\((.*?)\)\s*\{\s*\*features \|= (AEAD_CPU_\w+);\s*\}', body, re.S)
print('if-blocks with feature set: %d' % len(blocks))
gate = {}
for cond, feat in blocks:
    cond = ' '.join(cond.split())
    src = re.search(r'(leaf1_ecx|leaf1_edx|leaf7_ebx|leaf7_ecx)\s*>>\s*(\d+)', cond)
    if src:
        reg, bit = src.group(1), int(src.group(2))
    else:
        reg, bit = '-', '-'
    if 'zmm_ok' in cond:
        g = 'zmm_ok'
    elif 'ymm_ok' in cond:
        g = 'ymm_ok'
    else:
        g = 'none'
    gate[feat] = (reg, bit, g)
    print('  %-24s <- %-11s bit %-3s gate=%s' % (feat, reg, bit, g))

must_ymm = ['AEAD_CPU_AVX', 'AEAD_CPU_AVX2', 'AEAD_CPU_VAES', 'AEAD_CPU_VPCLMUL', 'AEAD_CPU_GFNI']
must_zmm = ['AEAD_CPU_AVX512F', 'AEAD_CPU_AVX512VL', 'AEAD_CPU_AVX512BW', 'AEAD_CPU_AVX512IFMA']
must_none = ['AEAD_CPU_AESNI', 'AEAD_CPU_PCLMUL', 'AEAD_CPU_SSSE3', 'AEAD_CPU_SSE41',
             'AEAD_CPU_SHA', 'AEAD_CPU_BMI', 'AEAD_CPU_BMI2', 'AEAD_CPU_ADX']
print()
bad = []
for f in must_ymm:
    if gate.get(f, (None, None, None))[2] != 'ymm_ok':
        bad.append((f, 'needs ymm_ok', gate.get(f)))
for f in must_zmm:
    if gate.get(f, (None, None, None))[2] != 'zmm_ok':
        bad.append((f, 'needs zmm_ok', gate.get(f)))
for f in must_none:
    if gate.get(f, (None, None, None))[2] != 'none':
        bad.append((f, 'needs none', gate.get(f)))
print('gating violations: %d' % len(bad))
for f, need, got in bad:
    print('  %s needs %s got %s' % (f, need, got))

# verify CPUID bit numbers against Intel SDM:
expected_bits = {
    'AEAD_CPU_AESNI': 25, 'AEAD_CPU_PCLMUL': 1, 'AEAD_CPU_SSSE3': 9, 'AEAD_CPU_SSE41': 19,
    'AEAD_CPU_AVX2': 5, 'AEAD_CPU_VAES': 9, 'AEAD_CPU_VPCLMUL': 10, 'AEAD_CPU_GFNI': 8,
    'AEAD_CPU_AVX512F': 16, 'AEAD_CPU_AVX512VL': 31, 'AEAD_CPU_AVX512BW': 30,
    'AEAD_CPU_SHA': 29, 'AEAD_CPU_BMI': 3, 'AEAD_CPU_BMI2': 8, 'AEAD_CPU_ADX': 19,
    'AEAD_CPU_AVX512IFMA': 21,
}
print()
print('=== CPUID bit-number check (Intel SDM) ===')
bitbad = []
for f, want in expected_bits.items():
    got = gate.get(f, (None, None, None))[1]
    ok = (got == want)
    if not ok:
        bitbad.append((f, want, got))
    print('  %-24s want=%-3d got=%-3s %s' % (f, want, got, 'OK' if ok else 'MISMATCH'))
print()
print('bit mismatches: %d' % len(bitbad))

