import hashlib
import io
import subprocess

ROOT = '/mnt/f/AEAD'
P = 'src/sp4/s390x_cpacf.c'
TREE = 'build-sha-s390x'
BIN = TREE + '/tests/digest/test_digest_kat'
EMU = 'qemu-s390x -L /usr/s390x-linux-gnu -cpu max'

orig = io.open(ROOT + '/' + P, encoding='utf-8', newline='').read()
OLD = ('        s390x_kimd((unsigned long)S390X_FC_KIMD_SHA_512, state, data,\n'
       '                   nblocks * 128u);\n')
NEW = ('        s390x_kimd((unsigned long)S390X_FC_KIMD_SHA_512, state, data,\n'
       '                   nblocks * 64u);\n')

io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(
    orig.replace(OLD, NEW, 1))
subprocess.run('cmake --build %s -j16' % TREE, shell=True, cwd=ROOT,
               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
r = subprocess.run('%s %s' % (EMU, BIN), shell=True, capture_output=True,
                   text=True, timeout=560, cwd=ROOT,
                   env={'AEAD_DIGEST_BACKEND': 's390x-kimd',
                        'AEAD_KAT_TIER': 's390x-kimd-sha512', 'PATH': '/usr/bin:/bin'})
out = r.stdout + r.stderr
io.open(ROOT + '/build/sp228-mutant-detail.log', 'w',
        encoding='utf-8', newline='').write(out)
print('rc=%d' % r.returncode)
for line in out.splitlines():
    if 'FAILED' in line or 'Mismatch' in line or 'mismatch' in line:
        print('  ', line.strip()[:120])

io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(orig)
print('restored:', hashlib.sha256(
    io.open(ROOT + '/' + P, encoding='utf-8', newline='').read().encode()
).hexdigest() == hashlib.sha256(orig.encode()).hexdigest())
subprocess.run('cmake --build %s -j16' % TREE, shell=True, cwd=ROOT,
               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
print('rebuild done')

