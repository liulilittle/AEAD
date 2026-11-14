#!/usr/bin/env python3
# SP311: verify the new bit-30 boundary test kills the >>30 mutant.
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
                         '--output-on-failure', '-R', 'soft_core'],
                        capture_output=True, text=True, timeout=590, cwd=ROOT)
    return r2.returncode, (r2.stdout + r2.stderr)[-800:]

rc, out = run_test()
print('=== GREEN ===')
print('  soft_core rc=%d' % rc)
assert rc == 0, out

# MUTANT B (non-equivalent): >> 31 -> >> 30.
old = '    return (uint32_t)((v - 1u) >> 31) & 1u;'
new = '    return (uint32_t)((v - 1u) >> 30) & 1u;'
assert old in orig, 'anchor not found'
io.open(H, 'w', encoding='utf-8', newline='').write(orig.replace(old, new))
rc, out = run_test()
print('=== MUTANT B: >> 31 -> >> 30 (with new bit-30 test) ===')
print('  soft_core rc=%d' % rc)
print('  *** SURVIVED (still a blind spot!) ***' if rc == 0 else '  (KILLED -- blind spot closed)')
io.open(H, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_test()
print('=== GREEN: restored ===')
print('  soft_core rc=%d' % rc)

