#!/usr/bin/env python3
# SP265: macros used ONLY in their own header -- neither documented nor consumed.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
SRC = os.path.join(ROOT, 'src')
TESTS = os.path.join(ROOT, 'tests')
DOCS = os.path.join(ROOT, 'docs')
BENCH = os.path.join(ROOT, 'bench')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

DEFINE = re.compile(r'#define\s+([A-Z][A-Z0-9_]*)', re.M)

hdr = {}
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
                               errors='replace').read())
    for m in DEFINE.finditer(t):
        hdr.setdefault(m.group(1), fn)

def all_text(base, exts=('.c', '.cpp', '.h', '.hpp', '.md', '.sh', '.py')):
    out = []
    for dirpath, dirnames, filenames in os.walk(base):
        dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git')]
        for fn in filenames:
            if fn.endswith(exts):
                try:
                    out.append(io.open(os.path.join(dirpath, fn), encoding='utf-8',
                                       errors='replace').read())
                except Exception:
                    pass
    return '\n'.join(out)

src_txt = all_text(SRC)
tests_txt = all_text(TESTS)
docs_txt = all_text(DOCS)
bench_txt = all_text(BENCH)

def is_guard(n):
    return n.endswith('_H') or n.endswith('_H_INCLUDED')

orphans = []
for n, fn in sorted(hdr.items()):
    if is_guard(n):
        continue
    pat = r'\b%s\b' % re.escape(n)
    if re.search(pat, src_txt):
        continue
    if re.search(pat, tests_txt):
        continue
    if re.search(pat, docs_txt):
        continue
    if re.search(pat, bench_txt):
        continue
    orphans.append((n, fn))

print('=== macros used ONLY in their own header: %d ===' % len(orphans))
for n, fn in orphans:
    print('  %-42s %s' % (n, fn))

