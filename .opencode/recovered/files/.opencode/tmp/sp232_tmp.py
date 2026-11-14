import io, os

ROOT = '/mnt/f/AEAD'
targets = [
    'scripts/perf-floor-gate.sh',
    'scripts/verify-s390x-gate.sh',
    'scripts/ed25519/ct_negative_control.sh',
    'scripts/ed25519/interop.sh',
    'scripts/ed25519/redgreen.sh',
    'scripts/gen-kats.py',
]
for t in targets:
    p = os.path.join(ROOT, t)
    print('=== %s' % t)
    try:
        lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
    except Exception as e:
        print('   ERR %s' % e); continue
    for i, l in enumerate(lines[:90], 1):
        if '/tmp' in l or 'TMPDIR' in l:
            print('   %d: %s' % (i, l.rstrip()[:120]))

