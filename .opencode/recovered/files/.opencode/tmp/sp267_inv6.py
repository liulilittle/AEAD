#!/usr/bin/env python3
# SP267: struct field comments -- a comment that describes a DIFFERENT field's
# concept is a misplacement signal.  We compare the comment's tokens against
# the field name's own tokens and against every other field's tokens: if the
# comment matches another field's name better than its own, it is misplaced.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

FIELD = re.compile(
    r'^[ \t]*(?:(?P<type>[A-Za-z_][A-Za-z0-9_]*)\s+)?(?P<ptr>\*?\s*)?(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*;\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)

def toks(s):
    return set(t for t in re.split(r'[^a-z0-9]+', s.lower()) if len(t) >= 3)

suspect = []
total = 0
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in STRUCT.finditer(t):
        body = m.group(2)
        fields = [(mm.group('name'), mm.group('comment'))
                  for mm in FIELD.finditer(body)]
        names = set(n for n, _ in fields)
        for name, comment in fields:
            if not comment:
                continue
            total += 1
            ct = toks(comment)
            if not ct:
                continue
            own = toks(name)
            # Which other field's name shares the most tokens with the comment?
            best, best_score = None, 0
            for other in names - {name}:
                s = len(ct & toks(other))
                if s > best_score:
                    best, best_score = other, s
            own_score = len(ct & own)
            if best is not None and best_score > own_score:
                suspect.append((fn, m.group(3), name, comment, best))

print('=== fields with comments: %d ===' % total)
print('=== comments matching another field better than their own: %d ===' % len(suspect))
for fn, st, name, comment, best in suspect:
    print('  %-22s %-24s field=%-14s better-match=%s' % (fn, st, name, best))
    print('      %s' % comment[:70])

