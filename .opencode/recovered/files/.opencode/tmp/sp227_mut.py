import hashlib
import io
import subprocess
import sys

ROOT = '/mnt/f/AEAD'
H = 'include/aead/aead_digest.h'

orig = io.open(ROOT + '/' + H, encoding='utf-8', newline='').read()
io.open(ROOT + '/.opencode/backups/aead_digest.h.sp227', 'w',
        encoding='utf-8', newline='').write(orig)
sha0 = hashlib.sha256(orig.encode()).hexdigest()
print('baseline sha256', sha0[:16])


def run():
    r = subprocess.run('bash scripts/check-missing.sh',
                       shell=True, capture_output=True, text=True,
                       timeout=300, cwd=ROOT)
    return r.returncode, r.stdout + r.stderr


print('--- baseline')
rc, out = run()
tail = [l for l in out.splitlines() if 'missing count' in l]
print('   rc=%d  %s' % (rc, tail[-1] if tail else out.strip()[-60:]))

MARK = '\nAEAD_API int aead_sp227_probe_fn(void);\n'
io.open(ROOT + '/' + H, 'w', encoding='utf-8', newline='').write(
    orig.rstrip('\n') + '\n' + MARK)
print('--- mutant: declared but not defined')
rc, out = run()
hit = [l for l in out.splitlines() if 'aead_sp227_probe_fn' in l]
cnt = [l for l in out.splitlines() if 'missing count' in l]
print('   rc=%d  %s' % (rc, cnt[-1] if cnt else ''))
for l in hit:
    print('      ', l.strip()[:100])

io.open(ROOT + '/' + H, 'w', encoding='utf-8', newline='').write(orig)
same = hashlib.sha256(
    io.open(ROOT + '/' + H, encoding='utf-8', newline='').read().encode()
).hexdigest() == sha0
print('--- restored identical:', same)
rc, out = run()
cnt = [l for l in out.splitlines() if 'missing count' in l]
print('   rc=%d  %s' % (rc, cnt[-1] if cnt else ''))
print('MUTATION RESULT: %s' % ('PASS' if hit and same and rc == 0 else 'FAIL'))

