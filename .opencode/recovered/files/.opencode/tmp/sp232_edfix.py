import io, os, time
ROOT = '/mnt/f/AEAD'
BK = os.path.join(ROOT, '.opencode/backups')
ts = time.strftime('%Y%m%d-%H%M%S')
files = [
    'scripts/ed25519/ct_negative_control.sh',
    'scripts/ed25519/interop.sh',
    'scripts/ed25519/redgreen.sh',
]
old = 'BUILD=${1:-$ROOT/build}'
new = ('# $ROOT/build is a DOCUMENTS directory (ACCEPTANCE.md, audit reports), not a\n'
       '# CMake build tree; default to the deliver tree, which holds libaead.a.\n'
       'BUILD=${1:-$ROOT/build-deliver}')
for rel in files:
    p = os.path.join(ROOT, rel)
    s = io.open(p, encoding='utf-8', newline='').read()
    n = s.count(old)
    if n != 1:
        print('SKIP %s: %d occurrences' % (rel, n)); continue
    bkp = os.path.join(BK, os.path.basename(rel) + '.%s.sp232b' % ts)
    io.open(bkp, 'w', encoding='utf-8', newline='').write(s)
    io.open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
    print('OK %s -> %s' % (rel, os.path.basename(bkp)))

