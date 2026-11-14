#!/usr/bin/env python3
# SP368: cross-check aead_detect_x86 CPUID bit positions against aead_cpu.h
# feature-bit definitions and the OS-state gating.
import io, os, re
ROOT = '/mnt/f/AEAD'
hdr = io.open(os.path.join(ROOT, 'include/aead/aead_cpu.h'), encoding='utf-8', errors='replace').read()
cpu = io.open(os.path.join(ROOT, 'src/core/aead_cpu.c'), encoding='utf-8', errors='replace').read()

# feature bit definitions
fb = re.findall(r'#define\s+(AEAD_CPU_\w+)\s+(0x[0-9A-Fa-f]+)u', hdr)
print('feature bits (%d):' % len(fb))
for n, v in fb:
    print('  %-24s = %s' % (n, v))

# detection code: extract (leaf, register, bit) -> feature
det = re.search(r'aead_detect_x86\(uint32_t \*features\)\s*\{(.*?)\n\}', cpu, re.S)
body = det.group(1)
# find each "if (...) { *features |= AEAD_CPU_X; }" with the bit source
# patterns: leaf1_ecx >> N, leaf1_edx >> N, leaf7_ebx >> N, leaf7_ecx >> N
mapping = []
for m in re.finditer(r'if\s*\(([^)]*)\)\s*\{\s*\*features \|= (AEAD_CPU_\w+);', body):
    cond, feat = m.group(1), m.group(2)
    # extract the bit source
    src = re.search(r'(leaf1_ecx|leaf1_edx|leaf7_ebx|leaf7_ecx)\s*>>\s*(\d+)', cond)
    if src:
        reg, bit = src.group(1), int(src.group(2))
        # determine OS gating from condition
        gated = 'ymm_ok' if 'ymm_ok' in cond else ('zmm_ok' if 'zmm_ok' in cond else 'none')
        mapping.append((feat, reg, bit, gated))
    else:
        # e.g. "if (((leaf1_ecx >> 25) & 1u) != 0u)"
        src2 = re.search(r'\(\((\w+)\s*>>\s*(\d+)\)', cond)
        if src2:
            reg, bit = src2.group(1), int(src2.group(2))
            gated = 'ymm_ok' if 'ymm_ok' in cond else ('zmm_ok' if 'zmm_ok' in cond else 'none')
            mapping.append((feat, reg, bit, gated))

print()
print('detection mapping (%d):' % len(mapping))
for feat, reg, bit, gated in mapping:
    print('  %-24s <- %s bit %-2d  os_gate=%s' % (feat, reg, bit, gated))

# verify every x86 feature bit in the header is detected
x86_bits = [n for n, v in fb if n not in ('AEAD_CPU_NEON', 'AEAD_CPU_ARM_AES', 'AEAD_CPU_ARM_PMULL', 'AEAD_CPU_ARM_SHA2',
                                           'AEAD_CPU_RISCV_RVV', 'AEAD_CPU_PPC_VSX', 'AEAD_CPU_PPC_CRYPTO',
                                           'AEAD_CPU_S390X_VX', 'AEAD_CPU_S390X_KDSA', 'AEAD_CPU_MIPS_MSA',
                                           'AEAD_CPU_LOONG_LSX', 'AEAD_CPU_LOONG_LASX')]
detected = [f for f, r, b, g in mapping]
missing = [n for n in x86_bits if n not in detected]
print()
print('x86 feature bits not detected: %s' % missing)

# check OS gating correctness: AVX/AVX2/VAES/VPCLMUL/GFNI need ymm_ok;
# AVX512F/VL/BW/IFMA need zmm_ok; SHA/BMI/BMI2/ADX/AESNI/PCLMUL/SSSE3/SSE41 need none
must_ymm = ['AEAD_CPU_AVX', 'AEAD_CPU_AVX2', 'AEAD_CPU_VAES', 'AEAD_CPU_VPCLMUL', 'AEAD_CPU_GFNI']
must_zmm = ['AEAD_CPU_AVX512F', 'AEAD_CPU_AVX512VL', 'AEAD_CPU_AVX512BW', 'AEAD_CPU_AVX512IFMA']
must_none = ['AEAD_CPU_AESNI', 'AEAD_CPU_PCLMUL', 'AEAD_CPU_SSSE3', 'AEAD_CPU_SSE41',
             'AEAD_CPU_SHA', 'AEAD_CPU_BMI', 'AEAD_CPU_BMI2', 'AEAD_CPU_ADX']
print()
print('=== OS gating check ===')
gate = {f: g for f, r, b, g in mapping}
bad = []
for f in must_ymm:
    if gate.get(f) != 'ymm_ok':
        bad.append((f, 'needs ymm_ok', gate.get(f)))
for f in must_zmm:
    if gate.get(f) != 'zmm_ok':
        bad.append((f, 'needs zmm_ok', gate.get(f)))
for f in must_none:
    if gate.get(f) != 'none':
        bad.append((f, 'needs none', gate.get(f)))
print('gating violations: %d' % len(bad))
for f, need, got in bad:
    print('  %s needs %s but got %s' % (f, need, got))

