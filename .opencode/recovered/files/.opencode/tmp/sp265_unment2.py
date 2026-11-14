#!/usr/bin/env python3
# SP265: header macros never mentioned in docs, excluding include guards.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs')

def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)

DEFINE = re.compile(r'#define\s+([A-Z][A-Z0-9_]*)\s+(.+?)\s*(?:/\*|$)', re.M)

hdr = {}
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = strip_comments(io.open(os.path.join(HDR, fn), encoding='utf-8',
                               errors='replace').read())
    for m in DEFINE.finditer(t):
        hdr.setdefault(m.group(1), (fn, m.group(2).strip()))

doc_text = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles',)]
    for fn in sorted(filenames):
        if fn.endswith('.md'):
            doc_text.append(io.open(os.path.join(dirpath, fn), encoding='utf-8',
                                    errors='replace').read())
all_doc = '\n'.join(doc_text)

# Include guards: "<HEADER>_H" or "<HEADER>_H_INCLUDED".
def is_guard(n):
    return n.endswith('_H') or n.endswith('_H_INCLUDED')

unmentioned = sorted(n for n in hdr
                     if not is_guard(n)
                     and not re.search(r'\b%s\b' % re.escape(n), all_doc))
print('=== header macros: %d ===' % len(hdr))
print('=== never mentioned in docs (guards excluded): %d ===' % len(unmentioned))
for n in unmentioned:
    print('  %-42s %-22s %s' % (n, hdr[n][0], hdr[n][1][:40]))

