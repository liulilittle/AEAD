#!/usr/bin/env python3
# SP315: run only tag-verification tests (faster than the full suite).
import io, os, subprocess

ROOT = '/mnt/f/AEAD'
H = os.path.join(ROOT, 'src/aead/aead_common.c')
orig = io.open(H, encoding='utf-8', newline='').read()

def run_test():
    r = subprocess.run(['cmake', '--build', 'build/wsl-release-native'],
                       capture_output=True, text=True, timeout=590, cwd=ROOT)
    if r.returncode != 0:
        return -1, 'BUILD FAILED\n' + (r.stdout + r.stderr)[-600:]
    # tag verification appears in AEAD open() paths; run aead_gcm + aead_ccm.
    r2 = subprocess.run(['ctest', '--test-dir', 'build/wsl-release-native',
                         '--output-on-failure', '-R', 'aead_gcm|aead_ccm'],
                        capture_output=True, text=True, timeout=590, cwd=ROOT)
    return r2.returncode, (r2.stdout + r2.stderr)[-800:]

rc, out = run_test()
print('=== GREEN ===  rc=%d' % rc)
assert rc == 0, out

old = '    return aead_ct_memcmp(a, b, len);'
new = '    return 1 - aead_ct_memcmp(a, b, len);'
assert old in orig, 'anchor not found'
io.open(H, 'w', encoding='utf-8', newline='').write(orig.replace(old, new))
rc, out = run_test()
print('=== MUTANT tag_equal polarity reversal ===  rc=%d' % rc)
print('  *** SURVIVED (blind spot!) ***' if rc == 0 else '  (KILLED)')
io.open(H, 'w', encoding='utf-8', newline='').write(orig)

rc, out = run_test()
print('=== GREEN: restored ===  rc=%d' % rc)

