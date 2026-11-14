#!/usr/bin/env python3
# SP298: line 4 is a MEMBER line with a trailing comment -> in member_lines
# -> skipped.  So the "non-member" hits from my probe are false alarms.
# The MEMBERISH check only fires on STANDALONE comment lines (not member
# lines).  No defect.
#
# Next: check-doc-api-comments.py's `DECL` regex -- does it match a
# declaration inside a #if block whose #else branch has a DIFFERENT signature?
# The gate's decl_lines marks all lines of a declaration; the #if/#else bodies
# are separate declarations.  Check the real tree.
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DECL = re.compile(
    r'^[ \t]*(?:AEAD_API\s+)[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*;',
    re.M)
# find declarations inside #if/#else
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    lines = text.splitlines()
    in_if = False
    for m in DECL.finditer(text):
        ln = text.count('\n', 0, m.start())
        # check the preceding 5 lines for #if/#else
        for k in range(max(0, ln - 5), ln):
            s = lines[k].strip()
            if re.match(r'#\s*(if|else|elif|endif)\b', s):
                in_if = True
                break
        if in_if:
            print('%s :: line %d :: %s :: prev directive' % (fn, ln + 1, m.group(1)))
            in_if = False

