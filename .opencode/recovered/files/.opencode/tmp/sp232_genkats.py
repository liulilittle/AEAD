import io, os, time
ROOT = '/mnt/f/AEAD'
BK = os.path.join(ROOT, '.opencode/backups')
ts = time.strftime('%Y%m%d-%H%M%S')
rel = 'scripts/gen-kats.py'
p = os.path.join(ROOT, rel)
s = io.open(p, encoding='utf-8', newline='').read()
old = 'DOCS = os.environ.get("AEAD_DOCS", "/tmp/aead-docs")'
new = ('# Scratch for fetched authoritative documents.  It lives under the repo:\n'
       '# the AGENTS.md hard constraint forbids system TEMP, and the Windows-backed\n'
       '# /mnt/f mount cannot hold FIFOs or other POSIX-only objects.\n'
       'DOCS = os.environ.get("AEAD_DOCS", os.path.join(ROOT, ".opencode", "tmp", "aead-docs"))')
assert s.count(old) == 1, s.count(old)
bkp = os.path.join(BK, os.path.basename(rel) + '.%s.sp232' % ts)
io.open(bkp, 'w', encoding='utf-8', newline='').write(s)
io.open(p, 'w', encoding='utf-8', newline='').write(s.replace(old, new))
print('OK %s -> %s' % (rel, os.path.basename(bkp)))

