#!/usr/bin/env python3
# SP290: check-doc-macro-values.py blind spots:
#  (1) doc_blocks() only matches fences with the info string on the SAME line
#      as the opening fence and the closing fence ALONE on its line.  A fence
#      with trailing spaces or a closing fence with trailing text is missed.
#  (2) The value regex [^\n]+ captures the rest of the line -- a multi-line
#      macro value (with backslash continuation) is truncated.
#  (3) header_defines() also truncates multi-line values.
import io, os, re
ROOT = '/mnt/f/AEAD'
D = os.path.join(ROOT, 'docs/api')
# (1) fences with trailing spaces / closing fence with text
issues = []
for f in sorted(os.listdir(D)):
    if not f.endswith('.md'):
        continue
    lines = io.open(os.path.join(D, f), encoding='utf-8', errors='replace').read().split('\n')
    for i, line in enumerate(lines):
        if re.match(r'^\s*(```|~~~)\s*\S*\s*$', line):
            fence = line.strip()[0:3]
            # closing fence with trailing text
            for j in range(i + 1, len(lines)):
                if re.match(r'^\s*' + re.escape(fence) + r'\s*\S', lines[j]):
                    issues.append((f, j + 1, lines[j].strip()[:50]))
                    break
print('=== closing fences with trailing text: %d ===' % len(issues))
for f, ln, s in issues[:10]:
    print('  %-30s %-5d %s' % (f, ln, s))

# (2) multi-line macro values in headers
INC = os.path.join(ROOT, 'include/aead')
multi = []
for f in sorted(os.listdir(INC)):
    if not f.endswith('.h'):
        continue
    txt = io.open(os.path.join(INC, f), encoding='utf-8', errors='replace').read()
    for m in re.finditer(r'#\s*define\s+([A-Za-z_][A-Za-z0-9_]*)\s+([^\n]+)', txt):
        if m.group(2).rstrip().endswith('\\'):
            multi.append((f, m.group(1), m.group(2).strip()[:60]))
print()
print('=== multi-line macro values in headers: %d ===' % len(multi))
for f, n, s in multi[:10]:
    print('  %-22s %-24s %s' % (f, n, s))

