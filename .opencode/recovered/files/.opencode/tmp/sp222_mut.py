import io
import os
import shutil
import subprocess
import sys

P = 'src/arm/sve2_kernels.c'
BASE = '.opencode/backups/sve2_kernels.c.sp222-final'
shutil.copy2(P, BASE)
orig = io.open(P, encoding='utf-8', newline='').read()
print('baseline saved; original sha256',
      __import__('hashlib').sha256(orig.encode()).hexdigest()[:16])

OLD = ('int aead_arm_sve2_available(void)\n{\n'
       '#if defined(__linux__) && defined(__aarch64__)\n'
       '    return (getauxval(AT_HWCAP2) & HWCAP2_SVE2) != 0;\n')
NEW = ('int aead_arm_sve2_available(void)\n{\n'
       '#if defined(__linux__) && defined(__aarch64__)\n'
       '    return 1; /* SP222 mutation: claim SVE2 unconditionally */\n')
assert OLD in orig, 'anchor missing'
io.open(P, 'w', encoding='utf-8', newline='').write(orig.replace(OLD, NEW, 1))
print('mutation applied')


def run(cmd, timeout=400):
    return subprocess.run(cmd, shell=True, capture_output=True, text=True,
                          timeout=timeout, cwd='/mnt/f/AEAD')


b = run('cmake --build build-sve2 -j16')
print('build rc=%d' % b.returncode)
if b.returncode != 0:
    print(b.stdout[-2000:])

r = run('cd build-sve2 && ctest -R sve2 --output-on-failure')
out = r.stdout + r.stderr
red = r.returncode != 0
fails = [l.strip() for l in out.splitlines() if 'FAIL' in l or 'Failed' in l]
print('mutation run rc=%d red=%s' % (r.returncode, red))
for l in fails[:6]:
    print('   ', l[:140])

io.open(P, 'w', encoding='utf-8', newline='').write(orig)
print('restored')
b = run('cmake --build build-sve2 -j16')
print('rebuild rc=%d' % b.returncode)
r = run('cd build-sve2 && ctest -R sve2')
print('green after restore rc=%d' % r.returncode)
print('MUTATION RESULT: %s' % ('PASS' if red and r.returncode == 0 else 'FAIL'))

