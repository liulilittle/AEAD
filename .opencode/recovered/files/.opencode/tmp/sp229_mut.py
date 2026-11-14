import hashlib
import io
import subprocess

ROOT = '/mnt/f/AEAD'
P = 'tests/x86/test_gcm_fused_spills.c'


def sh(cmd, timeout=500):
    return subprocess.run(cmd, shell=True, capture_output=True, text=True,
                          timeout=timeout, cwd=ROOT)


def build(tree):
    return sh('cmake --build %s -j16' % tree).returncode


def ctest(tree, name):
    r = sh('cd %s && ctest -R "^%s$"' % (tree, name))
    txt = r.stdout + r.stderr
    if 'No tests were found' in txt:
        return 99, txt
    return r.returncode, txt


orig = io.open(ROOT + '/' + P, encoding='utf-8', newline='').read()
io.open(ROOT + '/.opencode/backups/test_gcm_fused_spills.c.sp229', 'w',
        encoding='utf-8', newline='').write(orig)
sha0 = hashlib.sha256(orig.encode()).hexdigest()
print('baseline sha256', sha0[:16])

print('--- baseline Release / Debug')
print('   deliver   rc=%d' % ctest('build-deliver', 'gcm_fused_spills')[0])
print('   ssl3-debug rc=%d' % ctest('build-ssl3-debug', 'gcm_fused_spills')[0])

OLD = '#define SPILL_CEILING 63'
NEW = '#define SPILL_CEILING 1'
assert orig.count(OLD) == 1
io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(
    orig.replace(OLD, NEW, 1))
print('--- mutant (ceiling 63 -> 1) build:')
print('   deliver   rc=%d' % build('build-deliver'))
print('   ssl3-debug rc=%d' % build('build-ssl3-debug'))

rel_rc, rel_txt = ctest('build-deliver', 'gcm_fused_spills')
dbg_rc, dbg_txt = ctest('build-ssl3-debug', 'gcm_fused_spills')
print('   Release  rc=%d %s' % (rel_rc, 'FAIL' if rel_rc else 'PASS'))
print('   Debug    rc=%d %s' % (dbg_rc, 'FAIL' if dbg_rc else 'PASS'))
for line in rel_txt.splitlines():
    if 'FAIL ' in line:
        print('      rel:', line.strip()[:100]); break
for line in dbg_txt.splitlines():
    if 'skipped' in line:
        print('      dbg:', line.strip()[:100]); break

io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(orig)
same = hashlib.sha256(
    io.open(ROOT + '/' + P, encoding='utf-8', newline='').read().encode()
).hexdigest() == sha0
print('--- restored identical:', same)
print('   rebuild deliver rc=%d' % build('build-deliver'))
print('   rebuild debug   rc=%d' % build('build-ssl3-debug'))
rel2, _ = ctest('build-deliver', 'gcm_fused_spills')
dbg2, _ = ctest('build-ssl3-debug', 'gcm_fused_spills')
print('   Release rc=%d  Debug rc=%d' % (rel2, dbg2))
print('MUTATION RESULT: %s' % ('PASS' if rel_rc not in (0, 99) and dbg_rc == 0
                               and rel2 == 0 and dbg2 == 0 and same else 'FAIL'))

