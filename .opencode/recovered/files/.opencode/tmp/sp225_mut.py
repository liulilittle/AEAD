import hashlib
import io
import subprocess
import sys

ROOT = '/mnt/f/AEAD'
P = 'src/sp4/ppc64le_sha.c'
BAK = '.opencode/backups/ppc64le_sha.c.sp225'
TREE = 'build-sha-ppc64le'

orig = io.open(ROOT + '/' + P, encoding='utf-8', newline='').read()
io.open(ROOT + '/' + BAK, 'w', encoding='utf-8', newline='').write(orig)
sha0 = hashlib.sha256(orig.encode()).hexdigest()
print('baseline sha256', sha0[:16])


def sh(cmd, timeout=560):
    return subprocess.run(cmd, shell=True, capture_output=True, text=True,
                          timeout=timeout, cwd=ROOT)


def ctest(name):
    r = sh('cd %s && ctest -R "^%s$"' % (TREE, name))
    txt = r.stdout + r.stderr
    ok = '100% tests passed' in txt or 'Passed' in txt and r.returncode == 0
    return r.returncode, ('PASS' if r.returncode == 0 else 'FAIL'), txt


print('--- baseline')
for t in ('digest_kat', 'digest_kat_ppc-sha'):
    rc, verdict, _ = ctest(t)
    print('   %-22s rc=%d %s' % (t, rc, verdict))

OLD = '    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,\n'
NEW = '    0x428a2f99u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,\n'
assert OLD in orig
io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(
    orig.replace(OLD, NEW, 1))
b = sh('cmake --build %s -j16' % TREE)
print('--- mutant build rc=%d' % b.returncode)
if b.returncode != 0:
    print('BROKEN BUILD -> not a valid red proof')
    io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(orig)
    sys.exit(1)

red_old = None
for t in ('digest_kat', 'digest_kat_ppc-sha'):
    rc, verdict, txt = ctest(t)
    print('   %-22s rc=%d %s' % (t, rc, verdict))
    if t == 'digest_kat':
        red_old = verdict
    else:
        red_new = verdict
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
for t in ('digest_kat', 'digest_kat_ppc-sha'):
    rc, verdict, _ = ctest(t)
    green[t] = verdict
    print('   %-22s rc=%d %s' % (t, rc, verdict))

verdict = ('PASS' if red_old == 'PASS' and red_new == 'FAIL'
           and green['digest_kat'] == 'PASS'
           and green['digest_kat_ppc-sha'] == 'PASS' and same else 'FAIL')
print('MUTATION RESULT: %s' % verdict)
print('  expectation: auto KAT blind (%s), forced tier red (%s), '
      'both green after restore' % (red_old, red_new))

