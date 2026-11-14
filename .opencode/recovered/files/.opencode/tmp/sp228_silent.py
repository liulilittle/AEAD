import hashlib
import io
import subprocess

ROOT = '/mnt/f/AEAD'
P = 'src/sp4/s390x_cpacf.c'
TREE = 'build-sha-s390x'
BIN = TREE + '/tests/digest/test_digest_kat'
EMU = 'qemu-s390x -L /usr/s390x-linux-gnu -cpu max'
LOG = ROOT + '/build/sp228-silent-mutant.log'

orig = io.open(ROOT + '/' + P, encoding='utf-8', newline='').read()
OLD = ('        s390x_kimd((unsigned long)S390X_FC_KIMD_SHA_512, state, data,\n'
       '                   nblocks * 128u);\n')
NEW = ('        s390x_kimd((unsigned long)S390X_FC_KIMD_SHA_512, state, data,\n'
       '                   nblocks * 128u);\n'
       '        state[0] ^= 1u;   /* MUTANT: silently corrupt the digest */\n')

assert orig.count(OLD) == 1


def build():
    return subprocess.run('cmake --build %s -j16' % TREE, shell=True, cwd=ROOT,
                          stdout=subprocess.DEVNULL,
                          stderr=subprocess.DEVNULL).returncode


def run_binary():
    r = subprocess.run('%s %s' % (EMU, BIN), shell=True, capture_output=True,
                       text=True, timeout=560, cwd=ROOT,
                       env={'AEAD_DIGEST_BACKEND': 's390x-kimd',
                            'AEAD_KAT_TIER': 's390x-kimd-sha512',
                            'PATH': '/usr/bin:/bin'})
    return r.returncode, r.stdout + r.stderr


print('--- baseline')
print('   build rc=%d' % build())
rc0, out0 = run_binary()
print('   binary rc=%d (0 expected)' % rc0)

io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(
    orig.replace(OLD, NEW, 1))
print('--- mutant build rc=%d' % build())
rc1, out1 = run_binary()
io.open(LOG, 'w', encoding='utf-8', newline='').write(out1)
print('   binary rc=%d' % rc1)
shown = 0
for line in out1.splitlines():
    if 'FAILED' in line or 'Mismatch' in line:
        print('     ', line.strip()[:110])
        shown += 1
        if shown >= 4:
            break

io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(orig)
print('--- restored:', hashlib.sha256(
    io.open(ROOT + '/' + P, encoding='utf-8', newline='').read().encode()
).hexdigest() == hashlib.sha256(orig.encode()).hexdigest())
print('--- restore build rc=%d' % build())
rc2, _ = run_binary()
print('   binary rc=%d (0 expected)' % rc2)
print('MUTATION RESULT: %s' % ('PASS' if rc0 == 0 and rc1 != 0 and rc2 == 0
                               else 'FAIL'))

