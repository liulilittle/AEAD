#!/usr/bin/env python3
# SP298: clean() handles single-line /* */ correctly.  But a MULTI-LINE
# /* ... */ in a macro value would be truncated by [^\n]+ (the value capture
# stops at the newline).  Check whether any header/doc macro value has a
# multi-line /* */.
import io, os, re
ROOT = '/mnt/f/AEAD'
INC = os.path.join(ROOT, 'include/aead')
DOCS = os.path.join(ROOT, 'docs/api')
def scan(base, exts):
    hits = []
    for dirpath, dirnames, filenames in os.walk(base):
        for fn in sorted(filenames):
            if not fn.endswith(exts):
                continue
            txt = io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read()
            for m in re.finditer(r'#\s*define\s+[A-Za-z_][A-Za-z0-9_]*\s+([^\n]+)', txt):
                v = m.group(1)
                if '/*' in v and '*/' not in v:
                    hits.append((os.path.relpath(os.path.join(dirpath, fn), ROOT), v.strip()[:50]))
    return hits
print('=== header macro values with unclosed /*: %d ===' % len(scan(INC, ('.h',))))
print('=== doc macro values with unclosed /*: %d ===' % len(scan(DOCS, ('.md',))))

