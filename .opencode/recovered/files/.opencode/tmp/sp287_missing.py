#!/usr/bin/env python3
# SP287: the "members>1" count is an artifact of counting words in the
# COMMENT (e.g. "portable C99, always available" has 3 words).  The real
# question: does MEMBER miss a SECOND member on the same line?
# The SLH-DSA lines have two members and NO comment.  Check whether MEMBER
# matches the second member.
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
MEMBER = re.compile(
    r'^[ \t]*(?P<name>[A-Z][A-Z0-9_]*)\s*(?:=\s*(?P<value>[^,]+?))?\s*,?\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)
ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
# For each enum, collect the set of member names the gate sees, and compare
# with the true member names (comma-separated identifiers).
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in ENUM.finditer(text):
        body = m.group(2)
        seen = set(mm.group('name') for mm in MEMBER.finditer(body))
        # true members: strip comments, split on commas, take identifiers
        cleaned = re.sub(r'/\*.*?\*/', '', body, flags=re.S)
        true = set(re.findall(r'\b([A-Z][A-Z0-9_]*)\b', cleaned))
        # 'typedef'/'enum' words are not members; filter by the enum's own
        # naming: keep only names that appear as a member (not the typedef
        # keyword).  Simpler: true - {'typedef','enum'} minus the type name.
        true.discard('typedef')
        true.discard('enum')
        missing = true - seen
        if missing:
            print('%s :: %s :: MEMBER missed %d: %s' % (
                fn, m.group(3), len(missing), sorted(missing)[:8]))

