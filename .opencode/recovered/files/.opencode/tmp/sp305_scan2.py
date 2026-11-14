#!/usr/bin/env python3
# SP305: the old code_blocks (now shared blocks) treats a mismatched closing
# fence as "end of document" (the block runs to EOF).  Is that the intended
# behaviour?  A mismatched fence is a markdown defect; swallowing the rest of
# the document is surprising.  But changing it could alter gate results.
# Check: does any doc have mismatched fences?
import io, os, re
ROOT = '/mnt/f/AEAD'
DOCS = os.path.join(ROOT, 'docs')
bad = []
for dirpath, dirnames, filenames in os.walk(DOCS):
    for f in filenames:
        if not f.endswith('.md'):
            continue
        p = os.path.join(dirpath, f)
        t = io.open(p, encoding='utf-8', errors='replace').read()
        lines = t.split('\n')
        i = 0
        while i < len(lines):
            m = re.match(r'^\s*(```|~~~)\s*(\S*)\s*$', lines[i])
            if m:
                fence = m.group(1)
                j = i + 1
                while j < len(lines) and not re.match(r'^\s*' + re.escape(fence) + r'\s*$', lines[j]):
                    j += 1
                if j >= len(lines):
                    bad.append((os.path.relpath(p, ROOT), i + 1, fence))
                i = j
            i += 1
print('=== unclosed fence blocks: %d ===' % len(bad))
for rel, ln, fence in bad[:10]:
    print('  %-44s line %d: %s' % (rel, ln, fence))

