#!/usr/bin/env python3
# SP341: show context (3 lines before/after) for each rc=$? hit.
import io, os
ROOT = '/mnt/f/AEAD'
targets = [
    ('scripts/build-s390x-endian.sh', 512),
    ('scripts/check-tree-coverage.sh', 94),
    ('scripts/gen-vectors.sh', 67),
    ('scripts/oracle-diff.sh', 104),
    ('scripts/oracle-diff.sh', 141),
    ('scripts/perf-floor-gate.sh', 776),
    ('scripts/perf-floor-gate.sh', 874),
    ('scripts/perf-floor-gate.sh', 912),
    ('scripts/qemu-matrix.sh', 354),
    ('scripts/qemu-smoke.sh', 138),
]
for path, ln in targets:
    p = os.path.join(ROOT, path)
    if not os.path.isfile(p):
        print('  MISSING %s' % path)
        continue
    lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
    print('=== %s:%d ===' % (path, ln))
    for i in range(max(0, ln - 4), min(len(lines), ln + 2)):
        marker = '>>' if i + 1 == ln else '  '
        print('  %s %4d: %s' % (marker, i + 1, lines[i].rstrip()[:100]))
    print()

