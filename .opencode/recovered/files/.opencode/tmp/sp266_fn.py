#!/usr/bin/env python3
import io, os, re

ROOT = '/mnt/f/AEAD'
macros = ['AEAD_CCM_MAX_BYTES_FOR_L', 'AEAD_VERSION_MAKE', 'AEAD_STATIC_ASSERT']

def all_text(base, exts=('.c', '.cpp', '.h', '.hpp', '.md', '.sh', '.py')):
    out = []
    for dirpath, dirnames, filenames in os.walk(base):
        dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git')]
        for fn in filenames:
            if fn.endswith(exts):
                try:
                    out.append((os.path.relpath(os.path.join(dirpath, fn), ROOT),
                                io.open(os.path.join(dirpath, fn), encoding='utf-8',
                                        errors='replace').read()))
                except Exception:
                    pass
    return out

for m in macros:
    print('=== %s ===' % m)
    for base in ('docs', 'src', 'tests', 'bench'):
        hits = [(rel, l.strip()[:90]) for rel, t in all_text(os.path.join(ROOT, base))
                for l in t.splitlines() if m in l]
        if hits:
            print('  [%s] %d hit(s)' % (base, len(hits)))
            for rel, l in hits[:3]:
                print('    %s: %s' % (rel, l))

