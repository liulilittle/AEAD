#!/usr/bin/env python3
# SP287: design the multi-member MEMBER pattern.
# A line may have several members: "A, B, C" or "A = 1, B = 2".
# Each member may carry a trailing comment: "A, /* c */ B, C".
# The gate needs: (a) the set of member names per line, (b) whether any
# member on the line has a trailing comment.
#
# Approach: split the line on commas that are NOT inside a comment, then
# match each part with a per-member pattern.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

ONE = re.compile(
    r'^[ \t]*(?P<name>[A-Z][A-Z0-9_]*)\s*(?:=\s*(?P<value>[^,]+?))?\s*'
    r'(?:/\*\s*(?P<comment>.*?)\s*\*/)?[ \t]*,?[ \t]*$')

def split_members(line):
    """Split a line into member parts, not splitting inside comments."""
    parts = []
    cur = ''
    i = 0
    in_comment = False
    while i < len(line):
        c = line[i]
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
total_enums = 0
missed = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in ENUM.finditer(text):
        body = m.group(2)
        total_enums += 1
        for ln, line in enumerate(body.splitlines()):
            s = line.strip()
            if not s or s.startswith('/*') or s.startswith('*'):
                continue
            for part in split_members(line):
                if ONE.match(part):
                    total_members += 1
                else:
                    missed.append((fn, m.group(3), ln, part.strip()[:50]))

print('=== enums: %d, members: %d ===' % (total_enums, total_members))
print('=== parts NOT matched by ONE: %d ===' % len(missed))
for fn, st, ln, s in missed[:15]:
    print('  %-22s %-28s %-4d %s' % (fn, st, ln, s))

