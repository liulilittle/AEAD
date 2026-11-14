import io, os, re
ROOT = '/mnt/f/AEAD'
for f in ['ct_negative_control', 'interop', 'redgreen']:
    p = os.path.join(ROOT, 'scripts/ed25519', f + '.sh')
    print('=== %s' % f)
    lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
    for i, l in enumerate(lines, 1):
        if re.search(r'\bD\b|rm -rf|ROOT=', l):
            print('   %d: %s' % (i, l.rstrip()[:120]))

