#!/usr/bin/env python3
# SP416c: verify x86 dependency chain is monotone.
# GFNI superset of AVX512; AVX512 superset of VAES; VAES superset of AVX2;
# AVX2 superset of AESNI.
sets = {
    'AESNI': {'AESNI', 'PCLMUL', 'SSE41'},
    'AVX2': {'AVX2', 'AESNI', 'PCLMUL'},
    'VAES': {'AVX2', 'VAES', 'AESNI', 'PCLMUL'},
    'AVX512': {'AVX512F', 'AVX512VL', 'AVX512BW', 'VAES', 'VPCLMUL'},
    'GFNI': {'GFNI', 'AVX512F', 'AVX512VL', 'AVX512BW', 'VAES', 'VPCLMUL'},
}
# VAES requires AVX2+VAES+AESNI+PCLMUL; AVX512 requires AVX512F/VL/BW+VAES+VPCLMUL
# GFNI requires GFNI + AVX512F/VL/BW + VAES + VPCLMUL
print('=== x86 chain ===')
print('  AESNI  <: AVX2  : %s' % (sets['AESNI'] <= sets['AVX2']))
print('  AVX2   <: VAES  : %s' % (sets['AVX2'] <= sets['VAES']))
print('  VAES   <: AVX512: %s' % (sets['VAES'] <= sets['AVX512']))
print('  AVX512 <: GFNI  : %s' % (sets['AVX512'] <= sets['GFNI']))
print()
print('=== required bits vs actual ===')
# VAES requires AVX2 (bit) + VAES + AESNI + PCLMUL
# AVX512 requires AVX512F/VL/BW + VAES + VPCLMUL (VAES implies AVX2)
# GFNI requires GFNI + AVX512F/VL/BW + VAES + VPCLMUL
print('  VAES set has AVX2: %s' % ('AVX2' in sets['VAES']))
print('  AVX512 set has VAES: %s' % ('VAES' in sets['AVX512']))
print('  GFNI set has AVX512F: %s' % ('AVX512F' in sets['GFNI']))
print('  GFNI set has VPCLMUL: %s' % ('VPCLMUL' in sets['GFNI']))
print()
print('all chain links present: %s' % all([
    sets['AESNI'] <= sets['AVX2'],
    sets['AVX2'] <= sets['VAES'],
    sets['VAES'] <= sets['AVX512'],
    sets['AVX512'] <= sets['GFNI'],
]))

