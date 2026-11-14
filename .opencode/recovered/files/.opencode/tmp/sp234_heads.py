import io, os
ROOT = '/mnt/f/AEAD'
for rel in ['scripts/digest-mutation.sh', 'scripts/build-perf-usability.sh',
            'scripts/test-async-usability.sh', 'scripts/cross-arch-identity.sh',
            'scripts/check-cxx-overhead.sh']:
    p = os.path.join(ROOT, rel)
    print('=' * 70)
    print(rel)
    lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
    for i, l in enumerate(lines[:22], 1):
        print('  %2d: %s' % (i, l[:110]))
    print('  ... total %d lines' % len(lines))
    # usage/exit hints
    for i, l in enumerate(lines, 1):
        if 'usage:' in l.lower() or 'Usage' in l or 'exit 0' in l:
            print('  hint %d: %s' % (i, l.strip()[:110]))

