import hashlib
import io
import subprocess
import sys

ROOT = '/mnt/f/AEAD'
P = 'src/soft/digest_api.c'
TREE = 'build-deliver'

orig = io.open(ROOT + '/' + P, encoding='utf-8', newline='').read()
io.open(ROOT + '/.opencode/backups/digest_api.c.sp226', 'w',
        encoding='utf-8', newline='').write(orig)
sha0 = hashlib.sha256(orig.encode()).hexdigest()
print('baseline sha256', sha0[:16])


def sh(cmd, timeout=560):
    return subprocess.run(cmd, shell=True, capture_output=True, text=True,
                          timeout=timeout, cwd=ROOT)


def ctest(name):
    """Run a ctest entry.  A missing entry reports rc=0 with
    'No tests were found', so that text is treated as an error."""
    r = sh('cd %s && ctest -R "^%s$"' % (TREE, name))
    txt = r.stdout + r.stderr
    if 'No tests were found' in txt:
        return 99, txt
    return r.returncode, txt


def report(label, name):
    rc, txt = ctest(name)
    verdict = 'PASS' if rc == 0 else ('FAIL' if rc != 99 else 'NO-SUCH-TEST')
    print('   %-34s rc=%d %s' % (label, rc, verdict))
    for line in txt.splitlines():
        if 'FAIL' in line:
            print('      ', line.strip()[:120])
            break
    return rc, verdict


print('--- baseline')
report('digest_dispatch', 'digest_dispatch')

OLD = '''    if (aead_digest_impl_supported(alg, AEAD_DIGEST_IMPL_MD5_AVX2)) {
        return AEAD_DIGEST_IMPL_MD5_AVX2;
    }
'''
NEW = '''#if 0
    if (aead_digest_impl_supported(alg, AEAD_DIGEST_IMPL_MD5_AVX2)) {
        return AEAD_DIGEST_IMPL_MD5_AVX2;
    }
#endif
'''
if orig.count(OLD) != 1:
    print('ANCHOR NOT UNIQUE'); sys.exit(2)

io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(
    orig.replace(OLD, NEW, 1))
b = sh('cmake --build %s -j16' % TREE)
print('--- mutant build rc=%d' % b.returncode)
if b.returncode != 0:
    print('BUILD BROKEN -> invalid red proof (D-317)')
    io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(orig)
    sys.exit(1)

rc, txt = report('digest_dispatch (mutant)', 'digest_dispatch')
r = sh('cd %s && env -u AEAD_DIGEST_BACKEND -u AEAD_GATE_TIER '
       './tests/digest/test_digest_dispatch 2>&1 | grep -E '
       '"MD5  |liveness"' % TREE)
print('   mutant output:')
for line in r.stdout.splitlines()[:4]:
    print('      ', line.strip()[:100])

io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(orig)
same = hashlib.sha256(
    io.open(ROOT + '/' + P, encoding='utf-8', newline='').read().encode()
).hexdigest() == sha0
print('--- restored identical:', same)
b = sh('cmake --build %s -j16' % TREE)
print('--- restore build rc=%d' % b.returncode)
rc2, _ = report('digest_dispatch (restored)', 'digest_dispatch')

print('MUTATION RESULT: %s' % ('PASS' if rc != 0 and rc != 99 and rc2 == 0
                               and same else 'FAIL'))

