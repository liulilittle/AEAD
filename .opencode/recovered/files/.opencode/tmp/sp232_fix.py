import io, os, time, sys

ROOT = '/mnt/f/AEAD'
BK = os.path.join(ROOT, '.opencode/backups')
os.makedirs(BK, exist_ok=True)
ts = time.strftime('%Y%m%d-%H%M%S')

jobs = [
    ('scripts/perf-floor-gate.sh',
     'TMP=$(mktemp -d "${TMPDIR:-/tmp}/perf-floor-gate.XXXXXX") || exit 2',
     'mkdir -p "$ROOT/.opencode/tmp"\n'
     'TMP=$(mktemp -d "$ROOT/.opencode/tmp/perf-floor-gate.XXXXXX") || exit 2'),
    ('scripts/verify-s390x-gate.sh',
     'WORK="$(mktemp -d "${TMPDIR:-/tmp}/aead-s390x-gate.XXXXXX")"',
     'mkdir -p "${ROOT_DIR}/.opencode/tmp"\n'
     'WORK="$(mktemp -d "${ROOT_DIR}/.opencode/tmp/aead-s390x-gate.XXXXXX")"'),
    ('scripts/ed25519/ct_negative_control.sh',
     'D=/tmp/aead-ed-leaky',
     'D="$ROOT/.opencode/tmp/aead-ed-leaky"'),
    ('scripts/ed25519/interop.sh',
     'D=/tmp/aead-ed-interop',
     'D="$ROOT/.opencode/tmp/aead-ed-interop"'),
    ('scripts/ed25519/redgreen.sh',
     'D=/tmp/aead-ed-redgreen',
     'D="$ROOT/.opencode/tmp/aead-ed-redgreen"'),
]

for rel, old, new in jobs:
    p = os.path.join(ROOT, rel)
    s = io.open(p, encoding='utf-8', newline='').read()
    n = s.count(old)
    if n != 1:
        print('SKIP %s: %d occurrences of %r' % (rel, n, old[:60]))
        continue
    bkp = os.path.join(BK, os.path.basename(rel) + '.%s.sp232' % ts)
    io.open(bkp, 'w', encoding='utf-8', newline='').write(s)
    s = s.replace(old, new)
    io.open(p, 'w', encoding='utf-8', newline='').write(s)
    print('OK   %s -> backup %s' % (rel, os.path.basename(bkp)))

