import hashlib
import io
import subprocess

ROOT = '/mnt/f/AEAD'
P = 'src/x86/sha3_avx512.c'
BMI = 'src/x86/sha3_bmi.c'

s = io.open(ROOT + '/' + P, encoding='utf-8', newline='').read()
bad = '    0x0000000000000002ull, 0x0000000000008082ull,\n'
good = '    0x0000000000000001ull, 0x0000000000008082ull,\n'
assert bad in s, 'mutant anchor not found'
s = s.replace(bad, good, 1)
io.open(ROOT + '/' + P, 'w', encoding='utf-8', newline='').write(s)
print('restored line 32 to the reference value')


def sh(cmd, timeout=560):
    return subprocess.run(cmd, shell=True, capture_output=True, text=True,
                          timeout=timeout, cwd=ROOT)


# Independent cross-check: the two round-constant tables must agree byte for
# byte apart from their symbol names.
import re
avx = io.open(ROOT + '/' + P, encoding='utf-8').read()
bmi = io.open(ROOT + '/' + BMI, encoding='utf-8').read()


def table(txt, name):
    i = txt.index(name + '[24] = {')
    j = txt.index('};', i)
    body = txt[i:j]
    body = re.sub(r'^.*\[24\] = \{', '', body, flags=re.S)
    return [x.strip() for x in body.strip().split(',\n') if x.strip()]


a = table(avx, 'aead_sha3_avx512_rc')
b = table(bmi, 'aead_keccak_bmi_rndc')
print('table entries: avx512=%d bmi=%d' % (len(a), len(b)))
print('tables identical:', a == b)
if a != b:
    for k, (x, y) in enumerate(zip(a, b)):
        if x != y:
            print('  first diff at %d: avx=%s bmi=%s' % (k, x, y))
            break

print('sha256 now:', hashlib.sha256(
    io.open(ROOT + '/' + P, encoding='utf-8', newline='').read().encode()
).hexdigest()[:16])
io.open(ROOT + '/.opencode/backups/sha3_avx512.c.sp225b', 'w',
        encoding='utf-8', newline='').write(s)
b = sh('cmake --build build-deliver -j16')
print('rebuild rc=%d warn=%d' % (
    b.returncode, (b.stdout + b.stderr).count('warning:')))
r = sh('cd build-deliver && ctest -R "^digest_kat_avx512$"')
print('digest_kat_avx512 rc=%d' % r.returncode)
print('  green' if r.returncode == 0 else '  STILL RED')

