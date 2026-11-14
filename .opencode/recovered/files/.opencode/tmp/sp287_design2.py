#!/usr/bin/env python3
# SP287: the "missed parts" are the trailing comments of members that were
# split at the comma INSIDE the comment.  The split must not split inside a
# comment -- it does not, but the comment itself becomes a part.  Filter out
# parts that are pure comments.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

ONE = re.compile(
    r'^[ \t]*(?P<name>[A-Z][A-Z0-9_]*)\s*(?:=\s*(?P<value>[^,]+?))?\s*'
    r'(?:/\*\s*(?P<comment>.*?)\s*\*/)?[ \t]*,?[ \t]*$')

def split_members(line):
    parts = []
    cur = ''
    i = 0
    in_comment = False
    while i < len(line):
        if not in_comment and line.startswith('/*', i):
            in_comment = True
            cur += '/*'
            i += 2
            continue
        if in_comment and line.startswith('*/', i):
            in_comment = False
            cur += '*/'
            i += 2
            continue
        c = line[i]
        if c == ',' and not in_comment:
            parts.append(cur)
            cur = ''
            i += 1
            continue
        cur += c
        i += 1
    if cur.strip():
        parts.append(cur)
    return parts

ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

total_members = 0
missed = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in ENUM.finditer(text):
        body = m.group(2)
        for ln, line in enumerate(body.splitlines()):
            s = line.strip()
            if not s or s.startswith('/*') or s.startswith('*'):
                continue
            for part in split_members(line):
                ps = part.strip()
                if not ps:
                    continue
                if ONE.match(part):
                    total_members += 1
                elif ps.startswith('/*') and ps.endswith('*/'):
                    continue
                else:
                    missed.append((fn, m.group(3), ln, ps[:60]))

print('=== members: %d ===' % total_members)
print('=== parts NOT matched (excluding pure comments): %d ===' % len(missed))
for fn, st, ln, s in missed[:15]:
    print('  %-22s %-28s %-4d %s' % (fn, st, ln, s))

