import io, os, re
ROOT = '/mnt/f/AEAD'
pat = re.compile(r'mktemp')
hits = []
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'scripts')):
    dirnames[:] = [d for d in dirnames if d != '__pycache__']
    for fn in sorted(filenames):
        if not fn.endswith(('.sh', '.py')):
            continue
        p = os.path.join(dirpath, fn)
        rel = os.path.relpath(p, ROOT).replace('\\', '/')
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for i, line in enumerate(s.splitlines(), 1):
            if 'mktemp' in line:
                hits.append((rel, i, line.strip()[:120]))
print('total mktemp mentions: %d' % len(hits))
print('--- NOT using .opencode/tmp:')
for rel, i, t in hits:
    if '.opencode/tmp' not in t:
        print('  %s:%d: %s' % (rel, i, t))

