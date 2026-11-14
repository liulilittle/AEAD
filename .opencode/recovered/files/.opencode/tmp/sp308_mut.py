#!/usr/bin/env python3
# SP308: mutation test -- break aead_ct_is_zero_u32 while keeping `v` used.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
H = os.path.join(ROOT, 'src/core/aead_internal.h')
orig = io.open(H, encoding='utf-8', newline='').read()

def run_ctest():
    r = subprocess.run(['cmake', '--build', os.path.join(ROOT, 'build/wsl-release-native')],
                       capture_output=True, text=True, timeout=590, cwd=ROOT)
    if r.returncode != 0:
        return -1, r.stdout + r.stderr
    r2 = subprocess.run(['ctest', '--test-dir', 'build/wsl-release-native',
                         '--output-on-failure'],
                        capture_output=True, text=True, timeout=590, cwd=ROOT)
    return r2.returncode, r2.stdout + r2.stderr

rc, out = run_ctest()
print('=== GREEN ===')
print('  ctest rc=%d' % rc)
assert rc == 0, out[-800:]

# MUTANT A: break the constant-time primitive (return 0 always, keep v used).
old = '    return (uint32_t)((v - 1u) >> 31) & 1u;'
new = '    (void)v; return 0u;'
assert old in orig, 'anchor not found'
io.open(H, 'w', encoding='utf-8', newline='').write(orig.replace(old, new))
rc, out = run_ctest()
print('=== MUTANT A: aead_ct_is_zero_u32 returns 0 ===')
print('  ctest rc=%d' % rc)
print('  *** SURVIVED ***' if rc == 0 else '  (KILLED)')
io.open(H, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_ctest()
print('=== GREEN: restored ===')
print('  ctest rc=%d' % rc)

