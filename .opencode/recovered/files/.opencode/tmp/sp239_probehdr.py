import io, os
ROOT = '/mnt/f/AEAD'
for name in ['sm4-block-entries-probe.c', 'sm4-cbc-chain-probe.c',
             'sm4-round-cost-probe.c', 'sha3-permutation-probe.c',
             'sm4-ctr-floor-probe.c']:
    p = os.path.join(ROOT, 'scripts', 'probes', name)
    lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
    print('=== %s' % name)
    n = 0
    for l in lines[:40]:
        s = l.strip()
        if s.startswith('*') or s.startswith('/*') or s.startswith('//'):
            print('  ' + s.lstrip('/* ').rstrip(' */')[:120])
            n += 1
        elif n > 2:
            break
    print()

