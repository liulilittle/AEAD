import io, os, re
ROOT = '/mnt/f/AEAD'
pats = ['gen_legacy_oracle', 'gen_tls10_vectors', 'gen_oracle_vectors']
for dirpath, dirnames, filenames in os.walk(ROOT):
    if '/build' in dirpath.replace('\\', '/') and '/build' in dirpath.replace('\\','/'):
        pass
    for fn in filenames:
        p = os.path.join(dirpath, fn)
        rel = os.path.relpath(p, ROOT)
        if rel.startswith('.opencode/backups'):
            continue
        try:
            s = io.open(p, encoding='utf-8', errors='replace').read()
        except Exception:
            continue
        for pat in pats:
            if pat in s:
                line = s[:s.index(pat)].count('\n') + 1
                print('%s:%d  (%s)' % (rel, line, pat))

