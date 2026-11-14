#!/usr/bin/env python3
# SP314: polarity-reversal mutation -- `1u - f(v)` -> `f(v)` in aead_ct_memcmp.
# This inverts the return value: equal buffers report 1, unequal report 0.
# The polarity test (core_ct_memcmp_polarity) must kill it.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
H = os.path.join(ROOT, 'src/core/aead_core.c')
orig = io.open(H, encoding='utf-8', newline='').read()

def run_test():
    r = subprocess.run(['cmake', '--build', 'build/wsl-release-native'],
                       capture_output=True, text=True, timeout=590, cwd=ROOT)
    if r.returncode != 0:
        return -1, 'BUILD FAILED\n' + (r.stdout + r.stderr)[-600:]
    r2 = subprocess.run(['ctest', '--test-dir', 'build/wsl-release-native',
                         '--output-on-failure', '-R', 'soft_core'],
                        capture_output=True, text=True, timeout=590, cwd=ROOT)
    return r2.returncode, (r2.stdout + r2.stderr)[-800:]

rc, out = run_test()
print('=== GREEN ===  rc=%d' % rc)
assert rc == 0, out

old = '    return (int)(1u - aead_ct_is_zero_u32(diff));'
new = '    return (int)(aead_ct_is_zero_u32(diff));'
assert old in orig, 'anchor not found'
io.open(H, 'w', encoding='utf-8', newline='').write(orig.replace(old, new))
rc, out = run_test()
print('=== MUTANT polarity reversal ===  rc=%d' % rc)
print('  *** SURVIVED (blind spot!) ***' if rc == 0 else '  (KILLED)')
io.open(H, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_test()
print('=== GREEN: restored ===  rc=%d' % rc)

