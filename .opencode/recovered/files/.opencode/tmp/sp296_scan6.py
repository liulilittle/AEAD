#!/usr/bin/env python3
# SP296: line 157 is a #define DIRECTLY below the comment (no blank line).
# The gate's SP284 rule: "A run of #defines DIRECTLY below a comment block
# (no blank line between */ and the first #define) is part of that comment's
# subject: skip the whole run."  So line 158's declaration is covered by the
# comment at 153-156.  Verify the gate PASSes (it does).
# Check: is there a declaration whose PRECEDING #define is separated from the
# comment by a blank line (the boundary case)?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DECL = re.compile(
    r'^[ \t]*(?:AEAD_API\s+)[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*;',
    re.M)
cases = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    lines = text.splitlines()
    for m in DECL.finditer(text):
        ln = text.count('\n', 0, m.start())
        # walk back over #define lines
        j = ln - 1
        defines = 0
        while j >= 0 and lines[j].strip().startswith('#'):
            defines += 1
            j -= 1
        if defines and j >= 0:
            # j is the line above the #define run
            if lines[j].strip() == '':
                cases.append((fn, ln + 1, 'blank above #define run'))
            elif lines[j].strip().endswith('*/'):
                cases.append((fn, ln + 1, 'comment directly above #define run'))
print('=== declarations preceded by #define run: %d ===' % len(cases))
for fn, ln, kind in cases[:10]:
    print('  %-22s %-5d %s' % (fn, ln, kind))

