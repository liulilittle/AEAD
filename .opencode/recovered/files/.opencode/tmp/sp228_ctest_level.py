import hashlib
import io
import subprocess

ROOT = '/mnt/f/AEAD'
P = 'src/sp4/s390x_cpacf.c'
TREE = 'build-sha-s390x'
TEST = 'digest_kat_s390x-kimd-sha512'

orig = io.open(ROOT + '/' + P, encoding='utf-8', newline='').read()
OLD = ('        s390x_kimd((unsigned long)S390X_FC_KIMD_SHA_512, state, data,\n'
       '                   nblocks * 128u);\n')
NEW = OLD + '        state[0] ^= 1u;   /* MUTANT */\n'


def ctest():
    r = subprocess.run('cd %s && ctest -R "^%s$"' % (TREE, TEST), shell=True,
                       capture_output=True, text=True, timeout=560, cwd=ROOT)
    return r.returncode, r.stdout + r.stderr


print('--- baseline ctest')
rc, txt = ctest()
print('   rc=%d  %s' % (rc, 'PASS' if rc == 0 else 'FAIL'))

io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(
    orig.replace(OLD, NEW, 1))
subprocess.run('cmake --build %s -j16' % TREE, shell=True, cwd=ROOT,
               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
print('--- mutant ctest')
rc, txt = ctest()
print('   rc=%d  %s' % (rc, 'FAIL' if rc != 0 else 'PASS'))
for line in txt.splitlines():
    if 'Failed' in line or 'FAILED' in line:
        print('     ', line.strip()[:110])

io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(orig)
print('restored:', hashlib.sha256(
    io.open(ROOT + '/' + P, encoding='utf-8', newline='').read().encode()
).hexdigest() == hashlib.sha256(orig.encode()).hexdigest())
subprocess.run('cmake --build %s -j16' % TREE, shell=True, cwd=ROOT,
               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
rc, _ = ctest()
print('--- restored ctest rc=%d  %s' % (rc, 'PASS' if rc == 0 else 'FAIL'))

