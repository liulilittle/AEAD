#!/usr/bin/env python3
# SP418b: distinguish real calls from comment mentions.
import io, os, re
ROOT = '/mnt/f/AEAD'
src_dir = os.path.join(ROOT, 'src')

def strip_comments(s):
    # remove /* ... */ block comments
    return re.sub(r'/\*.*?\*/', '', s, flags=re.S)

real = []
for root, dirs, files in os.walk(src_dir):
    for f in files:
        if not f.endswith('.c'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        sc = strip_comments(s)
        for m in re.finditer(r'aead_backend_note_use\s*\(\s*([^)]*?)\s*\)', sc):
            arg = ' '.join(m.group(1).split())
            line = sc[:m.start()].count('\n') + 1
            real.append((p.replace(ROOT + '/', ''), line, arg))

print('real note_use calls (comments stripped): %d' % len(real))
by_file = {}
for rel, line, arg in real:
    by_file.setdefault(rel, []).append((line, arg))
for rel in sorted(by_file):
    print('  %-40s %d' % (rel, len(by_file[rel])))
print()
args = {}
for _, _, a in real:
    args[a] = args.get(a, 0) + 1
print('arg distribution:')
for a, n in sorted(args.items(), key=lambda x: -x[1]):
    print('  %-60s %d' % (a[:60], n))

