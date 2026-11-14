import hashlib
import io
import subprocess
import sys

ROOT = '/mnt/f/AEAD'
P = 'src/sp4/s390x_cpacf.c'
TREE = 'build-sha-s390x'
TEST = 'digest_kat_s390x-kimd-sha512'

orig = io.open(ROOT + '/' + P, encoding='utf-8', newline='').read()
io.open(ROOT + '/.opencode/backups/s390x_cpacf.c.sp228', 'w',
        encoding='utf-8', newline='').write(orig)
sha0 = hashlib.sha256(orig.encode()).hexdigest()
print('baseline sha256', sha0[:16])


def sh(cmd, timeout=560):
    return subprocess.run(cmd, shell=True, capture_output=True, text=True,
                          timeout=timeout, cwd=ROOT)


def ctest(name):
    r = sh('cd %s && ctest -R "^%s$"' % (TREE, name))
    txt = r.stdout + r.stderr
    if 'No tests were found' in txt:
        return 99, txt
    return r.returncode, txt


def report(label, name):
    rc, txt = ctest(name)
    v = 'PASS' if rc == 0 else ('FAIL' if rc != 99 else 'NO-SUCH-TEST')
    print('   %-40s rc=%d %s' % (label, rc, v))
    for line in txt.splitlines():
        if 'FAIL ' in line or 'FAILED' in line:
            print('      ', line.strip()[:120])
            break
    return rc


print('--- baseline')
b = sh('cmake --build %s -j16' % TREE)
print('   build rc=%d' % b.returncode)
report(TEST, TEST)

OLD = ('        s390x_kimd((unsigned long)S390X_FC_KIMD_SHA_512, state, data,\n'
       '                   nblocks * 128u);\n')
NEW = ('        s390x_kimd((unsigned long)S390X_FC_KIMD_SHA_512, state, data,\n'
       '                   nblocks * 64u);\n')
print('   anchor count:', orig.count(OLD))
if orig.count(OLD) != 1:
    sys.exit(2)

io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(
    orig.replace(OLD, NEW, 1))
b = sh('cmake --build %s -j16' % TREE)
print('--- mutant build rc=%d' % b.returncode)
if b.returncode != 0:
    print('BUILD BROKEN -> invalid red proof (D-317)')
    io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(orig)
    sys.exit(1)

rc_mut = report(TEST + ' (mutant)', TEST)

io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(orig)
same = hashlib.sha256(
    io.open(ROOT + '/' + P, encoding='utf-8', newline='').read().encode()
).hexdigest() == sha0
print('--- restored identical:', same)
b = sh('cmake --build %s -j16' % TREE)
print('--- restore build rc=%d' % b.returncode)
rc_ok = report(TEST + ' (restored)', TEST)

print('MUTATION RESULT: %s' % ('PASS' if rc_mut not in (0, 99) and rc_ok == 0
                               and same else 'FAIL'))

