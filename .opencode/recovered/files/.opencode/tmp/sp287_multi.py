#!/usr/bin/env python3
# SP287: does MEMBER miss multi-member lines, and does that matter?
# The 6 lines have TWO members each.  MEMBER's pattern is anchored ^...$ with
# re.M, so a line with two members matches only the FIRST (the second is
# after a comma, and the pattern's [^,]+? value group cannot span it).
# Check: does MEMBER match the first member of each such line?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
MEMBER = re.compile(
    r'^[ \t]*(?P<name>[A-Z][A-Z0-9_]*)\s*(?:=\s*(?P<value>[^,]+?))?\s*,?\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)
ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in ENUM.finditer(text):
        body = m.group(2)
        for mm in MEMBER.finditer(body):
            ln = body.count('\n', 0, mm.start())
            line = body.splitlines()[ln]
            # count members on the line
            n = len(re.findall(r'\b[A-Z][A-Z0-9_]*\b', line))
            if n > 1:
                print('%s :: %s :: line %d :: members=%d :: %s' % (
                    fn, m.group(3), ln, n, line.strip()[:70]))

