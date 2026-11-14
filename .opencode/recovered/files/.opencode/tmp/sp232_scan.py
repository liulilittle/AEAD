import io, os, re

ROOT = '/mnt/f/AEAD'
patterns = {
    'mkfifo': re.compile(r'\bmkfifo\b'),
    'unix_socket': re.compile(r'socket\.AF_UNIX|AF_UNIX'),
    'hardlink': re.compile(r'\bln\s+(?!-s\b)(?!-f\b)[^\n|;&]*'),
    'symlink': re.compile(r'\bln\s+-s\b'),
    'tmp_path': re.compile(r'/tmp\b'),
    'mktemp_tmp': re.compile(r'mktemp[^\n]*\s/tmp\b'),
    'xattr': re.compile(r'setfattr|getfattr'),
    'flock': re.compile(r'\bflock\b'),
}

hits = {}
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'scripts')):
    for fn in sorted(filenames):
        p = os.path.join(dirpath, fn)
        try:
            s = io.open(p, encoding='utf-8', errors='replace').read()
        except Exception:
            continue
        for name, rx in patterns.items():
            for m in rx.finditer(s):
                line = s[:m.start()].count('\n') + 1
                txt = s.splitlines()[line-1].strip()
                hits.setdefault(name, []).append((os.path.relpath(p, ROOT), line, txt[:110]))

for name in patterns:
    print('=== %s: %d hit(s)' % (name, len(hits.get(name, []))))
    for f, l, t in hits.get(name, []):
        print('   %s:%d: %s' % (f, l, t))

