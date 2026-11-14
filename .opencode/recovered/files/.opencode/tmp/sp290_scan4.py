#!/usr/bin/env python3
# SP290: examples/ uses no whitelisted macro.  Does it use ANY public macro
# that all_text() would otherwise miss?  Compare the set of public macros
# referenced in examples/ vs the gate's 'used' determination.
import io, os, re
ROOT = '/mnt/f/AEAD'
INC = os.path.join(ROOT, 'include/aead')
# collect public macro names
names = set()
for f in sorted(os.listdir(INC)):
    if not f.endswith('.h'):
        continue
    txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
    txt = re.sub(r'/\*.*?\*/', '', txt, flags=re.S)
    for m in re.finditer(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)', txt):
        names.add(m.group(1))
# scan examples/
ex_text = ''
for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, 'examples')):
    for fn in sorted(filenames):
        try:
            ex_text += io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read()
        except Exception:
            pass
used_in_examples = sorted(n for n in names if re.search(r'\b%s\b' % re.escape(n), ex_text))
print('=== public macros referenced in examples/: %d ===' % len(used_in_examples))
for n in used_in_examples[:30]:
    print('  ' + n)

