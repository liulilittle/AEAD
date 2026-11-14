#!/usr/bin/env python3
# SP310: equivalent-mutant test -- `& 1u` -> `& 3u` is EQUIVALENT for the
# result of `>> 31` (0 or 1).  A test suite that cannot distinguish it has an
# equivalence blind spot.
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
                         '--output-on-failure', '-R', 'aead_gcm|aead_ccm|aead_ocb'],
                        capture_output=True, text=True, timeout=590, cwd=ROOT)
    return r2.returncode, (r2.stdout + r2.stderr)[-800:]

rc, out = run_ctest()
print('=== GREEN ===')
print('  ctest rc=%d' % rc)
assert rc == 0, out

# MUTANT A (equivalent): & 1u -> & 3u.  For x = (v-1)>>31 in {0,1},
# x & 3 == x & 1, so this MUST survive (proving equivalence).
old = '    return (uint32_t)((v - 1u) >> 31) & 1u;'
new = '    return (uint32_t)((v - 1u) >> 31) & 3u;'
assert old in orig, 'anchor not found'
io.open(H, 'w', encoding='utf-8', newline='').write(orig.replace(old, new))
rc, out = run_ctest()
print('=== MUTANT A (equivalent): & 1u -> & 3u ===')
print('  ctest rc=%d' % rc)
print('  *** SURVIVED (equivalent, as expected) ***' if rc == 0 else '  (KILLED -- NOT equivalent!)')
io.open(H, 'w', encoding='utf-8', newline='').write(orig)

# MUTANT B (non-equivalent): >> 31 -> >> 30.  For v-1 in [2^30, 2^31),
# >>30 & 1 == 1 but >>31 & 1 == 0 -- a real behavioural change.
old2 = '    return (uint32_t)((v - 1u) >> 31) & 1u;'
new2 = '    return (uint32_t)((v - 1u) >> 30) & 1u;'
assert old2 in orig, 'anchor B not found'
io.open(H, 'w', encoding='utf-8', newline='').write(orig.replace(old2, new2))
rc, out = run_ctest()
print('=== MUTANT B (non-equivalent): >> 31 -> >> 30 ===')
print('  ctest rc=%d' % rc)
print('  *** SURVIVED (test blind spot!) ***' if rc == 0 else '  (KILLED)')
io.open(H, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_ctest()
print('=== GREEN: restored ===')
print('  ctest rc=%d' % rc)

