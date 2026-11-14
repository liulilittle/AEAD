import hashlib
import io
import subprocess

ROOT = '/mnt/f/AEAD'
P = 'src/sp4/s390x_cpacf.c'
TREE = 'build-sha-s390x'

orig = io.open(ROOT + '/' + P, encoding='utf-8', newline='').read()
OLD = ('        s390x_kimd((unsigned long)S390X_FC_KIMD_SHA_512, state, data,\n'
       '                   nblocks * 128u);\n')
NEW = ('        s390x_kimd((unsigned long)S390X_FC_KIMD_SHA_512, state, data,\n'
       '                   nblocks * 64u);\n')

io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(
    orig.replace(OLD, NEW, 1))
subprocess.run('cmake --build %s -j16' % TREE, shell=True, cwd=ROOT)
r = subprocess.run(
    'cd %s && ctest -R "^digest_kat_s390x-kimd-sha512$" --output-on-failure'
    % TREE, shell=True, capture_output=True, text=True, timeout=560, cwd=ROOT)
out = r.stdout + r.stderr
print('rc=%d' % r.returncode)
for line in out.splitlines():
    if 'FAILED' in line or 'RUN ' in line and 'kat' in line:
        print('  ', line.strip()[:110])

io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(orig)
same = hashlib.sha256(
    io.open(ROOT + '/' + P, encoding='utf-8', newline='').read().encode()
).hexdigest() == hashlib.sha256(orig.encode()).hexdigest()
print('restored:', same)
subprocess.run('cmake --build %s -j16' % TREE, shell=True, cwd=ROOT)
print('rebuild done')

