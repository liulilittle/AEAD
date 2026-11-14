import hashlib
import io
import subprocess
import sys

P = 'src/sp4/riscv64_zkn.c'
BASE = '.opencode/backups/riscv64_zkn.c.sp223-final'
orig = io.open(P, encoding='utf-8', newline='').read()
io.open(BASE, 'w', encoding='utf-8', newline='').write(orig)
sha0 = hashlib.sha256(orig.encode()).hexdigest()
print('baseline sha256', sha0[:16])

# Mutation: the Zkn probe always reports "present".  On a qemu CPU without Zkn
# this makes the dispatcher choose the Zknh kernels, which then execute
# instructions the CPU does not implement -- the whole point of the gate.
OLD = '\t/* No runtime probe available; trust the build ISA. */\n'
if OLD not in orig:
    print('ANCHOR MISSING')
    sys.exit(1)
NEW = ''
# Instead of touching the #else branch, make the probe return non-zero before
# it ever consults /proc/cpuinfo.
OLD2 = ('	int v = __atomic_load_n(&cached, __ATOMIC_ACQUIRE);\n' if False else None)
target = ('	unsigned found = 0;\n'
          '#if defined(__linux__) && !defined(AEAD_ZKN_NO_CPUINFO)\n')
if target not in orig:
    print('ANCHOR2 MISSING')
    sys.exit(1)
mut = orig.replace(target,
                   '	unsigned found = AEAD_RV_ZKN | AEAD_RV_ZKSED | AEAD_RV_ZKSH |'
                   ' AEAD_RV_ZKNH; /* SP223 mutation: lie about Zkn */\n'
                   '#if defined(__linux__) && !defined(AEAD_ZKN_NO_CPUINFO)\n', 1)
# Neutralise the probe body so the lie survives: make the fopen path skip.
mut = mut.replace('	fp = fopen("/proc/cpuinfo", "r");\n',
                  '	fp = NULL; /* SP223 mutation */\n', 1)
io.open(P, 'w', encoding='utf-8', newline='').write(mut)
print('mutation applied')


def run(cmd, timeout=500):
    return subprocess.run(cmd, shell=True, capture_output=True, text=True,
                          timeout=timeout, cwd='/mnt/f/AEAD')


b = run('cmake --build build-deliver-riscv64 -j16')
print('mutant build rc=%d' % b.returncode)
if b.returncode != 0:
    print('BUILD BROKEN -> invalid red proof (D-317)')
    for l in (b.stdout + b.stderr).splitlines():
        if 'error:' in l:
            print('   ', l[:140])
    io.open(P, 'w', encoding='utf-8', newline='').write(orig)
    sys.exit(1)

Q = ('qemu-riscv64 -L /usr/riscv64-linux-gnu -cpu rv64 '
     'build-deliver-riscv64/tests/digest/test_digest_kat')
r = run(Q)
print('mutant digest_kat on CPU WITHOUT zkn: rc=%d' % r.returncode)
tail = [l for l in (r.stdout + r.stderr).splitlines() if l.strip()][-4:]
for l in tail:
    print('   ', l[:130])
red = r.returncode != 0

io.open(P, 'w', encoding='utf-8', newline='').write(orig)
print('restored identical:', hashlib.sha256(
    io.open(P, encoding='utf-8', newline='').read().encode()).hexdigest() == sha0)
b = run('cmake --build build-deliver-riscv64 -j16')
print('rebuild rc=%d' % b.returncode)
r = run(Q)
print('clean digest_kat on same CPU: rc=%d' % r.returncode)
print('MUTATION RESULT: %s' % ('PASS' if red and r.returncode == 0 else 'FAIL'))

