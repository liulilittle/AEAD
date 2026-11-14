#!/usr/bin/env python3
# SP267: struct field comments -- a comment naming a DIFFERENT field of the
# same struct is a misplacement signal.  Both `backticked` and bare mentions.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

FIELD = re.compile(
    r'^[ \t]*(?:(?P<type>[A-Za-z_][A-Za-z0-9_]*)\s+)?(?P<ptr>\*?\s*)?(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*;\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)

suspect = []
total = 0
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in STRUCT.finditer(t):
        body = m.group(2)
        names = set(mm.group('name') for mm in FIELD.finditer(body))
        for mm in FIELD.finditer(body):
            name, comment = mm.group('name'), mm.group('comment')
            if not comment:
                continue
            total += 1
            words = set(re.findall(r'`([a-z_][a-z0-9_]*)`', comment))
            words |= set(re.findall(r'\b([a-z_][a-z0-9_]{2,})\b', comment.lower()))
            wrong = words & (names - {name})
            if wrong:
                suspect.append((fn, m.group(3), name, comment, sorted(wrong)))

print('=== fields with comments: %d ===' % total)
print('=== comments naming a different field: %d ===' % len(suspect))
for fn, st, name, comment, wrong in suspect:
    print('  %-22s %-24s field=%-14s names %s' % (fn, st, name, wrong))
    print('      %s' % comment[:70])

