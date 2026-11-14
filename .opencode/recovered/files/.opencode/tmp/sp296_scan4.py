#!/usr/bin/env python3
# SP296: 0 overlap.  But the gate's hdr dict is keyed by NAME -> set of
# signatures, so a double match would ADD two signatures (not double-count).
# The real risk: a doc block's declaration matched by both patterns would be
# checked TWICE (two diff entries).  Since 0 overlap, no issue.
#
# Next candidate: check-doc-api-comments.py's decl_lines vs conditional
# compilation (SP284).  A declaration inside an #if block: does the walk-back
# cross the #if boundary correctly?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
DECL = re.compile(
    r'^[ \t]*(?:AEAD_API\s+)[A-Za-z_][A-Za-z0-9_ \t\*]*?\b([a-z_][a-z0-9_]*)\s*\([^;{]*\)\s*;',
    re.M)
# find declarations preceded by #if/#endif
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    lines = text.splitlines()
    for m in DECL.finditer(text):
        ln = text.count('\n', 0, m.start())
        prev = lines[ln - 1].strip() if ln > 0 else ''
        if prev.startswith('#'):
            print('%s :: line %d :: prev=%r' % (fn, ln + 1, prev[:50]))

