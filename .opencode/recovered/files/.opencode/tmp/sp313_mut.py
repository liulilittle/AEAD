#!/usr/bin/env python3
# SP313: mutation `& 1u` -> `& 2u` is NON-equivalent on v=0 (diff=0, equal
# buffers): f(0)=1 -> 1-f=0 (equal), but &2u gives f(0)=0 -> 1-0=1 (unequal).
# Verify the test suite kills it.
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
H = os.path.join(ROOT, 'src/core/aead_internal.h')
orig = io.open(H, encoding='utf-8', newline='').read()

def run_test():
    r = subprocess.run(['cmake', '--build', 'build/wsl-release-native'],
                       capture_output=True, text=True, timeout=590, cwd=ROOT)
    if r.returncode != 0:
        return -1, 'BUILD FAILED\n' + (r.stdout + r.stderr)[-600:]
    r2 = subprocess.run(['ctest', '--test-dir', 'build/wsl-release-native',
                         '--output-on-failure', '-R', 'soft_core|modes_pkcs7'],
                        capture_output=True, text=True, timeout=590, cwd=ROOT)
    return r2.returncode, (r2.stdout + r2.stderr)[-800:]

rc, out = run_test()
print('=== GREEN ===  rc=%d' % rc)
assert rc == 0, out

old = '    return (uint32_t)((v - 1u) >> 31) & 1u;'
new = '    return (uint32_t)((v - 1u) >> 31) & 2u;'
assert old in orig, 'anchor not found'
io.open(H, 'w', encoding='utf-8', newline='').write(orig.replace(old, new))
rc, out = run_test()
print('=== MUTANT & 2u (non-equivalent at v=0) ===  rc=%d' % rc)
print('  *** SURVIVED (blind spot!) ***' if rc == 0 else '  (KILLED)')
io.open(H, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_test()
print('=== GREEN: restored ===  rc=%d' % rc)

