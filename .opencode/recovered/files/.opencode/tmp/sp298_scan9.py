#!/usr/bin/env python3
# SP298: line 46 is preceded by `#ifdef __cplusplus / extern "C" { / #endif`
# (lines 40-42).  The gate's walk-back skips conditional-compilation lines,
# so the comment at 44-45 covers line 46.  Correct -- no defect.
#
# Next: check-doc-macro-values.py's `clean()` strips // comments but NOT
# /* */ spanning multiple lines.  A doc inlining a macro with a /* */ value
# would be truncated.  Check.
import io, os, re
ROOT = '/mnt/f/AEAD'
D = os.path.join(ROOT, 'docs/api')
# find #define values containing /* (multi-line comment)
hits = []
for f in sorted(os.listdir(D)):
    if not f.endswith('.md'):
        continue
    txt = io.open(os.path.join(D, f), encoding='utf-8', errors='replace').read()
    for m in re.finditer(r'#\s*define\s+[A-Za-z_][A-Za-z0-9_]*\s+([^\n]+)', txt):
        if '/*' in m.group(1):
            hits.append((f, m.group(1).strip()[:60]))
print('=== doc #define values containing /*: %d ===' % len(hits))
for f, s in hits[:10]:
    print('  %-30s %s' % (f, s))
# and in headers
INC = os.path.join(ROOT, 'include/aead')
hits2 = []
for f in sorted(os.listdir(INC)):
    if not f.endswith('.h'):
        continue
    txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
    for m in re.finditer(r'#\s*define\s+[A-Za-z_][A-Za-z0-9_]*\s+([^\n]+)', txt):
        if '/*' in m.group(1):
            hits2.append((f, m.group(1).strip()[:60]))
print('=== header #define values containing /*: %d ===' % len(hits2))
for f, s in hits2[:10]:
    print('  %-30s %s' % (f, s))

