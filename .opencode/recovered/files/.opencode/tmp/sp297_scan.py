#!/usr/bin/env python3
# SP297: check-doc-macro-usage.py's all_text() excludes the macro's own header
# by basename.  But it does NOT scan include/aead/ at all -- a macro used in
# ANOTHER public header counts as used (correct).  The real question: does
# all_text() scan 'include/aead/'?  No.  Is that correct?  A macro used in
# another public header SHOULD count as used.  But all_text() skips it
# because include/ is not in SOURCE_DIRS.
# Check: is any public macro used ONLY in another public header (not in
# src/tests/bench/docs/scripts/examples)?
import io, os, re
ROOT = '/mnt/f/AEAD'
INC = os.path.join(ROOT, 'include/aead')
# collect public macros
macros = {}
for f in sorted(os.listdir(INC)):
    if not f.endswith('.h'):
        continue
    txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
    txt = re.sub(r'/\*.*?\*/', '', txt, flags=re.S)
    for m in re.finditer(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)', txt):
        macros.setdefault(m.group(1), []).append(f)
# collect text the gate scans
SOURCE_DIRS = ['src', 'tests', 'bench', 'examples']
scanned = ''
for base in SOURCE_DIRS + ['docs', 'scripts']:
    for dirpath, dirnames, filenames in os.walk(os.path.join(ROOT, base)):
        dirnames[:] = [d for d in dirnames if d not in ('CMakeFiles', '.git', 'backups')]
        for fn in filenames:
            if fn.endswith(('.c', '.cpp', '.h', '.hpp', '.md', '.sh', '.py')):
                try:
                    scanned += io.open(os.path.join(dirpath, fn), encoding='utf-8', errors='replace').read()
                except Exception:
                    pass
# collect include/aead text (excluding each macro's own header)
inc_text = {}
for f in sorted(os.listdir(INC)):
    if not f.endswith('.h'):
        continue
    inc_text[f] = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
only_other_hdr = []
for name, defs in macros.items():
    own = defs[0]
    used_elsewhere = False
    for f, txt in inc_text.items():
        if f == own:
            continue
        if re.search(r'\b%s\b' % re.escape(name), txt):
            used_elsewhere = True
            break
    if used_elsewhere and not re.search(r'\b%s\b' % re.escape(name), scanned):
        only_other_hdr.append((name, own))
print('=== macros used ONLY in another public header: %d ===' % len(only_other_hdr))
for name, own in only_other_hdr[:15]:
    print('  %-34s %s' % (name, own))

