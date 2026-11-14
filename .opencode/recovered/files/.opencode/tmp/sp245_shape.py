import io, os

ROOT = '/mnt/f/AEAD'
for t in ['build-deliver-riscv64', 'build-deliver-arm32', 'build-deliver-aarch64']:
    p = os.path.join(ROOT, t, 'Testing/Temporary/LastTest.log')
    if not os.path.exists(p):
        print('%s: no log' % t)
        continue
    s = io.open(p, encoding='utf-8', errors='replace').read()
    lines = s.splitlines()
    print('=== %s: %d lines, %d bytes ===' % (t, len(lines), len(s)))
    for l in lines[:4]:
        print('  ' + repr(l[:100]))
    print()

