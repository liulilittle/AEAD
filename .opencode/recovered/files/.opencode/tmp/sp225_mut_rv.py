import hashlib
import io
import subprocess
import sys

ROOT = '/mnt/f/AEAD'
P = 'src/sp4/riscv64_zkn.c'
TREE = 'build-rv-sha'

orig = io.open(ROOT + '/' + P, encoding='utf-8', newline='').read()
io.open(ROOT + '/.opencode/backups/riscv64_zkn.c.sp225', 'w',
        encoding='utf-8', newline='').write(orig)
sha0 = hashlib.sha256(orig.encode()).hexdigest()
print('baseline sha256', sha0[:16])


def sh(cmd, timeout=560):
    return subprocess.run(cmd, shell=True, capture_output=True, text=True,
                          timeout=timeout, cwd=ROOT)


def ctest(name):
    r = sh('cd %s && ctest -R "^%s$"' % (TREE, name))
    return r.returncode, r.stdout + r.stderr


print('--- baseline')
base = {}
for t in ('digest_kat', 'digest_kat_riscv-zkn'):
    rc, _ = ctest(t)
    base[t] = rc
    print('   %-26s rc=%d %s' % (t, rc, 'PASS' if rc == 0 else 'FAIL'))

OLD = '0x428a2f98u'
NEW = '0x428a2f99u'
print('   occurrences of anchor:', orig.count(OLD))
if orig.count(OLD) == 0:
    print('NO ANCHOR -> cannot mutate')
    sys.exit(2)

io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(
    orig.replace(OLD, NEW, 1))
b = sh('cmake --build %s -j16' % TREE)
print('--- mutant build rc=%d' % b.returncode)
if b.returncode != 0:
    print('BUILD BROKEN -> invalid red proof (D-317)')
    io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(orig)
    sys.exit(1)

red = {}
for t in ('digest_kat', 'digest_kat_riscv-zkn'):
    rc, txt = ctest(t)
    red[t] = rc
    print('   %-26s rc=%d %s' % (t, rc, 'FAIL' if rc != 0 else 'PASS'))
    for line in txt.splitlines():
        if 'FAIL ' in line:
            print('      ', line.strip()[:120])
            break

io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(orig)
same = hashlib.sha256(
    io.open(ROOT + '/' + P, encoding='utf-8', newline='').read().encode()
).hexdigest() == sha0
print('--- restored identical:', same)
b = sh('cmake --build %s -j16' % TREE)
print('--- restore build rc=%d' % b.returncode)
green = {}
for t in ('digest_kat', 'digest_kat_riscv-zkn'):
    rc, _ = ctest(t)
    green[t] = rc
    print('   %-26s rc=%d %s' % (t, rc, 'PASS' if rc == 0 else 'FAIL'))

ok = (green['digest_kat'] == 0 and green['digest_kat_riscv-zkn'] == 0
      and red['digest_kat_riscv-zkn'] != 0 and same)
print('MUTATION RESULT: %s' % ('PASS' if ok else 'FAIL'))
print('  note: auto KAT rc while mutated = %d' % red['digest_kat'])

