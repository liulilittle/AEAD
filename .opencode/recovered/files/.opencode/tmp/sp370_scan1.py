#!/usr/bin/env python3
# SP370: inventory aead_backend_note_use call sites by file and enclosing function.
import io, os, re
ROOT = '/mnt/f/AEAD'
hits = {}
for root, dirs, files in os.walk(os.path.join(ROOT, 'src')):
    for f in files:
        if not f.endswith('.c'):
            continue
        p = os.path.join(root, f)
        s = io.open(p, encoding='utf-8', errors='replace').read()
        if 'aead_backend_note_use' not in s:
            continue
        # find enclosing function for each call
        lines = s.splitlines()
        cur_fn = '?'
        count = 0
        fns = {}
        for i, line in enumerate(lines, 1):
            m = re.match(r'^(?:static\s+)?(?:[\w\s\*]+?)\s+(\w+)\s*\([^;]*\)\s*$', line)
            if m and not line.strip().startswith(('if', 'for', 'while', 'switch', 'return')):
                cur_fn = m.group(1)
            if 'aead_backend_note_use' in line and '(' in line:
                count += 1
                fns.setdefault(cur_fn, 0)
                fns[cur_fn] += 1
        rel = p.replace(ROOT + '/', '')
        hits[rel] = (count, fns)
print('files with note_use: %d' % len(hits))
total = 0
for rel, (count, fns) in sorted(hits.items()):
    total += count
    print()
    print('%s: %d calls' % (rel, count))
    for fn, c in fns.items():
        print('    %-40s %d' % (fn, c))
print()
print('TOTAL note_use call sites: %d' % total)

