import io, os
ROOT = '/mnt/f/AEAD'
targets = [
 ('scripts/aead-mutation.sh', 56),
 ('scripts/digest-mutation.sh', 17),
 ('scripts/gen-vectors.sh', 58),
 ('scripts/oracle-diff.sh', 78),
 ('scripts/perf-floor-gate.sh', 646),
 ('scripts/qemu-matrix.sh', 310),
 ('scripts/qemu-smoke.sh', 131),
 ('scripts/ssl3-interop.sh', 37),
 ('scripts/tls12-resume-interop.sh', 41),
]
for rel, ln in targets:
    p = os.path.join(ROOT, rel)
    lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
    print('=== %s:%d' % (rel, ln))
    for i in range(max(0, ln - 4), min(len(lines), ln + 2)):
        mark = '>>' if i + 1 == ln else '  '
        print('  %s %d: %s' % (mark, i + 1, lines[i][:115]))
    # does the file define ROOT / ROOT_DIR / SCRIPT_DIR?
    for i, l in enumerate(lines[:60], 1):
        if ('ROOT=' in l or 'ROOT_DIR=' in l or 'SCRIPT_DIR=' in l) and not l.strip().startswith('#'):
            print('     def %d: %s' % (i, l.strip()[:100]))

