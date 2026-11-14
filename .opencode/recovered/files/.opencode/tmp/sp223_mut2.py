import hashlib
import io
import subprocess
import sys

P = 'src/sp4/sp4_ops.c'
BASE = '.opencode/backups/sp4_ops.c.sp223-final'
orig = io.open(BASE, encoding='utf-8', newline='').read()
sha0 = hashlib.sha256(orig.encode()).hexdigest()
cur = io.open(P, encoding='utf-8', newline='').read()
if cur != orig:
    io.open(P, 'w', encoding='utf-8', newline='').write(orig)
    print('reset to baseline')
print('baseline sha256', sha0[:16])

# Mutation: the LoongArch gate function reports "open" unconditionally.  That
# keeps every argument used (the kernel path is taken), so it compiles; and on
# qemu la464 (HWCAP without LASX) the test's expectation comes from
# aead_loongarch_lasx_available() -- which stays closed -- while the dispatch
# uses sp4_loongarch_lasx_on().  Wait: both read the same probe, so instead
# mutate the cached "on" verdict directly, which is what the dispatcher uses.
OLD = ('    if (v < 0) {\n'
       '        v = (aead_loongarch_lasx_available() != 0) ? 1 : 0;\n'
       '        __atomic_store_n(&cached, v, __ATOMIC_RELEASE);\n'
       '    }\n'
       '    return v;\n')
NEW = ('    if (v < 0) {\n'
       '        v = 1; /* SP223 mutation: dispatch ignores the gate */\n'
       '        __atomic_store_n(&cached, v, __ATOMIC_RELEASE);\n'
       '    }\n'
       '    return v;\n')
if OLD not in orig:
    print('ANCHOR MISSING')
    sys.exit(1)
io.open(P, 'w', encoding='utf-8', newline='').write(orig.replace(OLD, NEW, 1))
print('mutation applied')


def run(cmd, timeout=500):
    return subprocess.run(cmd, shell=True, capture_output=True, text=True,
                          timeout=timeout, cwd='/mnt/f/AEAD')


b = run('cmake --build build-deliver-loongarch64 -j16')
print('mutant build rc=%d' % b.returncode)
if b.returncode != 0:
    print('BUILD BROKEN -> not a red proof (D-317)')
    for l in (b.stdout + b.stderr).splitlines():
        if 'error:' in l or 'FAILED' in l:
            print('   ', l[:140])
    io.open(P, 'w', encoding='utf-8', newline='').write(orig)
    print('MUTATION RESULT: INVALID')
    sys.exit(1)

r = run('cd build-deliver-loongarch64 && ctest -R "^sp4_kat$" --output-on-failure')
out = r.stdout + r.stderr
red = r.returncode != 0
print('mutant sp4_kat rc=%d red=%s' % (r.returncode, red))
for line in out.splitlines():
    if 'chacha20_xor' in line or 'FAILED' in line or line.strip().startswith('FAIL'):
        print('   ', line.strip()[:130])

io.open(P, 'w', encoding='utf-8', newline='').write(orig)
print('restored identical:', hashlib.sha256(
    io.open(P, encoding='utf-8', newline='').read().encode()).hexdigest() == sha0)
b = run('cmake --build build-deliver-loongarch64 -j16')
print('rebuild rc=%d' % b.returncode)
r = run('cd build-deliver-loongarch64 && ctest -R "^sp4_kat$"')
print('green after restore rc=%d' % r.returncode)
print('MUTATION RESULT: %s' % ('PASS' if red and r.returncode == 0 else 'FAIL'))

