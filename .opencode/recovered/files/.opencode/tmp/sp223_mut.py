import hashlib
import io
import subprocess
import sys

P = 'src/sp4/sp4_ops.c'
BASE = '.opencode/backups/sp4_ops.c.sp223-final'
orig = io.open(P, encoding='utf-8', newline='').read()
io.open(BASE, 'w', encoding='utf-8', newline='').write(orig)
sha0 = hashlib.sha256(orig.encode()).hexdigest()
print('baseline sha256', sha0[:16])

# Mutation: make the LoongArch ChaCha20 dispatch ignore the gate.  The gate is
# what qemu la464 fails to advertise, so on that CPU the expected behaviour is
# "portable kernel runs".  Ignoring the gate means the LASX kernel runs and gets
# credited while the test expects SOFT -- CHECK_SLOT must catch that.
OLD = ('    if (sp4_loongarch_lasx_on() == 0) {\n'
       '        aead_chacha20_xor(out, in, len, key, nonce, counter);\n'
       '        SP4_NOTE_SOFT();\n'
       '        return;\n'
       '    }\n')
NEW = ('    if (0) { /* SP223 mutation: gate ignored */\n'
       '        aead_chacha20_xor(out, in, len, key, nonce, counter);\n'
       '        SP4_NOTE_SOFT();\n'
       '        return;\n'
       '    }\n')
if OLD not in orig:
    print('ANCHOR MISSING')
    sys.exit(1)
io.open(P, 'w', encoding='utf-8', newline='').write(orig.replace(OLD, NEW, 1))
print('mutation applied')


def run(cmd, timeout=500):
    return subprocess.run(cmd, shell=True, capture_output=True, text=True,
                          timeout=timeout, cwd='/mnt/f/AEAD')


b = run('cmake --build build-deliver-loongarch64 -j16')
print('build rc=%d' % b.returncode)
r = run('cd build-deliver-loongarch64 && ctest -R "^sp4_kat$" --output-on-failure')
out = r.stdout + r.stderr
red = r.returncode != 0
print('mutated sp4_kat rc=%d red=%s' % (r.returncode, red))
for line in out.splitlines():
    if 'sp9_credit chacha20_xor' in line or 'FAILED' in line or 'FAIL ' in line:
        print('   ', line.strip()[:130])

io.open(P, 'w', encoding='utf-8', newline='').write(orig)
print('restored; identical:', hashlib.sha256(
    io.open(P, encoding='utf-8', newline='').read().encode()).hexdigest() == sha0)
b = run('cmake --build build-deliver-loongarch64 -j16')
print('rebuild rc=%d' % b.returncode)
r = run('cd build-deliver-loongarch64 && ctest -R "^sp4_kat$"')
print('green after restore rc=%d' % r.returncode)
print('MUTATION RESULT: %s' % ('PASS' if red and r.returncode == 0 else 'FAIL'))

