#!/usr/bin/env python3
# SP301: check-doc-orphans.py scans SRC/TESTS/DOCS/BENCH but NOT examples/
# (unlike check-doc-macro-usage.py which SP291 fixed to add examples).
# A macro used ONLY in examples/ would be reported as an orphan here but
# NOT in check-doc-macro-usage.py -> inconsistent reports.
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
# collect public macros
macros = {}
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = re.sub(r'/\*.*?\*/', '', io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read(), flags=re.S)
    for m in re.finditer(r'#define\s+([A-Z][A-Z0-9_]*)', t, re.M):
        macros.setdefault(m.group(1), fn)

def all_text(base, exts=('.c', '.cpp', '.h', '.hpp', '.md', '.sh', '.py')):
    out = []
    if not os.path.isdir(base):
        return ''
    for dirpath, dirnames, filenames in os.walk(base):
        dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git')]
        for fn in filenames:
            if fn.endswith(exts):
                try:
                    out.append(io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read())
                except Exception:
                    pass
    return '\n'.join(out)

src = all_text(os.path.join(ROOT, 'src'))
tests = all_text(os.path.join(ROOT, 'tests'))
docs = all_text(os.path.join(ROOT, 'docs'))
bench = all_text(os.path.join(ROOT, 'bench'))
ex = all_text(os.path.join(ROOT, 'examples'))

only_examples = []
for n, fn in sorted(macros.items()):
    if n.endswith('_H') or n.endswith('_H_INCLUDED'):
        continue
    pat = r'\b%s\b' % re.escape(n)
    in_src = bool(re.search(pat, src))
    in_tests = bool(re.search(pat, tests))
    in_docs = bool(re.search(pat, docs))
    in_bench = bool(re.search(pat, bench))
    in_ex = bool(re.search(pat, ex))
    if not (in_src or in_tests or in_docs or in_bench) and in_ex:
        only_examples.append((n, fn))
print('=== macros used ONLY in examples/: %d ===' % len(only_examples))
for n, fn in only_examples:
    print('  %-42s %s' % (n, fn))

