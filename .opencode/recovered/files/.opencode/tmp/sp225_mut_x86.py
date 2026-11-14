import hashlib
import io
import subprocess
import sys

ROOT = '/mnt/f/AEAD'
P = 'src/x86/sha3_avx512.c'
TREE = 'build-deliver'

orig = io.open(ROOT + '/' + P, encoding='utf-8', newline='').read()
io.open(ROOT + '/.opencode/backups/sha3_avx512.c.sp225', 'w',
        encoding='utf-8', newline='').write(orig)
sha0 = hashlib.sha256(orig.encode()).hexdigest()
print('baseline sha256', sha0[:16])


def sh(cmd, timeout=560):
    return subprocess.run(cmd, shell=True, capture_output=True, text=True,
                          timeout=timeout, cwd=ROOT)


def ctest(name):
    r = sh('cd %s && ctest -R "^%s$"' % (TREE, name))
    return r.returncode, r.stdout + r.stderr


targets = ('digest_kat', 'digest_kat_bmi', 'digest_kat_avx512')
print('--- baseline')
for t in targets:
    rc, _ = ctest(t)
    print('   %-24s rc=%d %s' % (t, rc, 'PASS' if rc == 0 else 'FAIL'))

OLD = '    0x0000000000000001ull, 0x0000000000008082ull,\n'
NEW = '    0x0000000000000002ull, 0x0000000000008082ull,\n'
print('   anchor count:', orig.count(OLD))
if orig.count(OLD) == 0:
    print('NO ANCHOR'); sys.exit(2)
io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(
    orig.replace(OLD, NEW, 1))
b = sh('cmake --build %s -j16' % TREE)
print('--- mutant build rc=%d' % b.returncode)
if b.returncode != 0:
    print('BUILD BROKEN -> invalid red proof')
    io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(orig)
    sys.exit(1)

red = {}
for t in targets:
    rc, txt = ctest(t)
    red[t] = rc
    print('   %-24s rc=%d %s' % (t, rc, 'FAIL' if rc else 'PASS'))
    for line in txt.splitlines():
        if 'FAIL ' in line:
            print('      ', line.strip()[:110]); break

io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(orig)
same = hashlib.sha256(
    io.open(ROOT + '/' + P, encoding='utf-8', newline='').read().encode()
).hexdigest() == sha0
print('--- restored identical:', same)
b = sh('cmake --build %s -j16' % TREE)
print('--- restore build rc=%d' % b.returncode)
green = {}
for t in targets:
    rc, _ = ctest(t)
    green[t] = rc
    print('   %-24s rc=%d %s' % (t, rc, 'PASS' if rc else 'FAIL'))
print('MUTATION RESULT: %s' % ('PASS' if red['digest_kat_avx512'] != 0
                               and all(v == 0 for v in green.values()) and same
                               else 'FAIL'))
print('  auto KAT rc while mutated = %d (blind expected)'
      % red['digest_kat'])

