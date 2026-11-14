import hashlib
import io
import subprocess
import sys

P = 'src/sp4/ppc64le_sha.c'
BASE = '.opencode/backups/ppc64le_sha.c.sp224-final'
orig = io.open(P, encoding='utf-8', newline='').read()
io.open(BASE, 'w', encoding='utf-8', newline='').write(orig)
sha0 = hashlib.sha256(orig.encode()).hexdigest()
print('baseline sha256', sha0[:16])

# Mutation: one SHA-256 round constant of the VSX kernel.  This is the kernel
# that build-sha-ppc64le (qemu power9) now executes for the first time, so the
# digest KAT must notice.
OLD = '    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,\n'
NEW = '    0x428a2f99u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,\n'
if OLD not in orig:
    print('ANCHOR MISSING')
    sys.exit(1)
io.open(P, 'w', encoding='utf-8', newline='').write(orig.replace(OLD, NEW, 1))
print('mutation applied')


def run(cmd, timeout=500):
    return subprocess.run(cmd, shell=True, capture_output=True, text=True,
                          timeout=timeout, cwd='/mnt/f/AEAD')


b = run('cmake --build build-sha-ppc64le -j16')
print('mutant build rc=%d' % b.returncode)
if b.returncode != 0:
    print('BUILD BROKEN -> invalid red proof (D-317)')
    io.open(P, 'w', encoding='utf-8', newline='').write(orig)
    sys.exit(1)

r = run('cd build-sha-ppc64le && ctest -R "^digest_kat$" --output-on-failure')
out = r.stdout + r.stderr
red = r.returncode != 0
print('mutant digest_kat rc=%d red=%s' % (r.returncode, red))
for l in out.splitlines():
    if 'FAIL' in l or 'Failed' in l:
        print('   ', l.strip()[:130])

io.open(P, 'w', encoding='utf-8', newline='').write(orig)
print('restored identical:', hashlib.sha256(
    io.open(P, encoding='utf-8', newline='').read().encode()).hexdigest() == sha0)
b = run('cmake --build build-sha-ppc64le -j16')
print('rebuild rc=%d' % b.returncode)
r = run('cd build-sha-ppc64le && ctest -R "^digest_kat$"')
print('green after restore rc=%d' % r.returncode)
print('MUTATION RESULT: %s' % ('PASS' if red and r.returncode == 0 else 'FAIL'))

