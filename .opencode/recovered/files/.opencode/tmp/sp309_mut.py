#!/usr/bin/env python3
# SP309: mutation test -- break aead_ct_is_zero_u32, run the aead test dir.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
H = os.path.join(ROOT, 'src/core/aead_internal.h')
orig = io.open(H, encoding='utf-8', newline='').read()

def run_ctest():
    r = subprocess.run(['cmake', '--build', 'build/wsl-release-native'],
                       capture_output=True, text=True, timeout=590, cwd=ROOT)
    if r.returncode != 0:
        return -1, 'BUILD FAILED\n' + (r.stdout + r.stderr)[-600:]
    r2 = subprocess.run(['ctest', '--test-dir', 'build/wsl-release-native',
                         '--output-on-failure', '-R', '^(test_aead|test_ocb|test_gcm|test_ccm)'],
                        capture_output=True, text=True, timeout=590, cwd=ROOT)
    return r2.returncode, (r2.stdout + r2.stderr)[-800:]

rc, out = run_ctest()
print('=== GREEN ===')
print('  ctest rc=%d' % rc)
assert rc == 0, out

old = '    return (uint32_t)((v - 1u) >> 31) & 1u;'
new = '    (void)v;\n    return 0u;'
assert old in orig, 'anchor not found'
io.open(H, 'w', encoding='utf-8', newline='').write(orig.replace(old, new))
rc, out = run_ctest()
print('=== MUTANT A: aead_ct_is_zero_u32 returns 0 (v kept) ===')
print('  ctest rc=%d' % rc)
tail = out.strip().splitlines()[-1] if out.strip() else ''
print('  tail: %s' % tail[:100])
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED at test layer)')
io.open(H, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_ctest()
print('=== GREEN: restored ===')
print('  ctest rc=%d' % rc)

