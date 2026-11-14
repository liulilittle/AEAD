#!/usr/bin/env python3
# SP286: does the rewritten INLINE (re.M, non-greedy params) now match the
# 56 previously-missed inline definitions, and what is their comment state?
import io, os, re

ROOT = '/mnt/f/AEAD'
SRC = os.path.join(ROOT, 'src')

OLD = re.compile(
    r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\s+'
    r'[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*\{',
    re.M)
NEW = re.compile(
    r'^[ \t]*(?:static\s+inline|AEAD_INLINE)\s+'
    r'[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*?\)\s*\{',
    re.M)

def matches(pat, text):
    out = []
    for m in pat.finditer(text):
        ln = text.count('\n', 0, m.start())
        out.append((ln, m.group(1)))
    return out

total_old = 0
total_new = 0
by_file = {}
for dirpath, dirnames, filenames in os.walk(SRC):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git')]
    for fn in sorted(filenames):
        if not fn.endswith(('.h', '.hpp', '.inc')):
            continue
        p = os.path.join(dirpath, fn)
        text = io.open(p, encoding='utf-8', errors='replace').read()
        mo = matches(OLD, text)
        mn = matches(NEW, text)
        total_old += len(mo)
        total_new += len(mn)
        if len(mn) != len(mo):
            by_file[os.path.relpath(p, ROOT)] = (len(mo), len(mn))

print('=== OLD total: %d ===' % total_old)
print('=== NEW total: %d ===' % total_new)
print()
print('=== files where NEW found more ===')
for fn, (a, b) in sorted(by_file.items()):
    print('  %-42s old=%-3d new=%-3d (+%d)' % (fn, a, b, b - a))

