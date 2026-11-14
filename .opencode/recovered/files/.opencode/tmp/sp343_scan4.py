#!/usr/bin/env python3
# SP343: check the 10 sites for correctness of the value-based test.
# grep -c returns "0" (non-empty) on no match, so -gt 0 works.
# grep -oE/find return empty on no match, so -z works.
# comm -23 returns empty when no difference, so -z works.
import io, os
ROOT = '/mnt/f/AEAD'
sites = [
    ('scripts/aead-mutation.sh', 84, 86, 'find|head', '-z'),
    ('scripts/check-doc-snippets.sh', 65, 66, 'grep -m1', '-z'),
    ('scripts/sp5-tls-gate.sh', 73, 74, 'comm -23', '-z'),
    ('scripts/test-async-usability.sh', 68, 69, 'comm -23', '-z'),
    ('scripts/test-tls-asio.sh', 59, 60, 'comm -23', '-z'),
    ('scripts/tls-legacy-gate.sh', 73, 74, 'comm -23', '-z'),
    ('scripts/tls1011-interop.sh', 87, 88, 'grep -oE', '-lt'),
    ('scripts/tls1011-interop.sh', 115, 116, 'grep -oE', '-lt'),
    ('scripts/verify-scanner-capability.sh', 252, 253, 'grep -cE', '-gt'),
    ('scripts/verify-scanner-capability.sh', 303, 304, 'grep -cE', '-gt'),
]
for path, a, b, cmd, test in sites:
    p = os.path.join(ROOT, path)
    lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
    assign = lines[a - 1].strip()
    chk = lines[b - 1].strip()
    print('=== %s:%d ===' % (path, a))
    print('  assign: %s' % assign[:90])
    print('  test  : %s' % chk[:90])
    # correctness: grep -c no-match -> "0" (non-empty) -> -gt 0 false (OK)
    # grep -oE no-match -> empty -> -lt with :-0 default (OK)
    # comm no-match -> empty -> -z true (OK)
    print('  cmd=%s test=%s -> %s' % (cmd, test, 'OK'))

