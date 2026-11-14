import io, os, re

ROOT = '/mnt/f/AEAD'
files = ['aead-mutation.sh', 'des_gate.sh', 'install-consume.sh',
         'sp5-tls-gate.sh', 'test-async-usability.sh', 'test-tls-asio.sh',
         'tls-legacy-gate.sh', 'qemu-matrix.sh', 'build-wsl.sh',
         'build-all.sh', 'build-s390x-endian.sh']
for fn in files:
    p = os.path.join(ROOT, 'scripts', fn)
    if not os.path.exists(p):
        print('%-28s (absent)' % fn)
        continue
    s = io.open(p, encoding='utf-8', errors='replace').read()
    hits = []
    for i, ln in enumerate(s.splitlines(), 1):
        if 'ctest' not in ln:
            continue
        if ln.lstrip().startswith('#'):
            continue
        hits.append((i, ln.strip()[:100]))
    print('=== %s ===' % fn)
    for i, l in hits[:5]:
        print('  %4d  %s' % (i, l))
    if not hits:
        print('  (no executable ctest lines)')
    print()

