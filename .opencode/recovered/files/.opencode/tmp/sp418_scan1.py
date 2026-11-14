#!/usr/bin/env python3
# SP418: enumerate all aead_backend_note_use call sites with their backend arg.
import io, os, re
ROOT = '/mnt/f/AEAD'
src_dir = os.path.join(ROOT, 'src')

calls = []
for root, dirs, files in os.walk(src_dir):
    for f in files:
        if not f.endswith('.c'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        for m in re.finditer(r'aead_backend_note_use\s*\(\s*([^)]*?)\s*\)', s):
            arg = ' '.join(m.group(1).split())
            line = s[:m.start()].count('\n') + 1
            rel = p.replace(ROOT + '/', '')
            calls.append((rel, line, arg))

print('total note_use call sites: %d' % len(calls))
by_file = {}
for rel, line, arg in calls:
    by_file.setdefault(rel, []).append((line, arg))
for rel in sorted(by_file):
    print('  %-40s %d' % (rel, len(by_file[rel])))
    for line, arg in by_file[rel]:
        print('      :%-5d %s' % (line, arg))

# distinct args
args = set(a for _, _, a in calls)
print()
print('distinct args: %s' % sorted(args))

