#!/usr/bin/env python3
# SP287: why does MEMBER fail on the split member part?
import re
MEMBER = re.compile(
    r'^[ \t]*(?P<name>[A-Z][A-Z0-9_]*)\s*(?:=\s*(?P<value>[^,]+?))?\s*'
    r'(?:/\*\s*(?P<comment>.*?)\s*\*/)?[ \t]*,?[ \t]*$',
    re.M)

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

line = '    AEAD_TLS_STATUS_NOT_A_CIPHER,    /* SCSV / signalling value */'
parts = split_members(line)
print('parts:', [repr(p) for p in parts])
for p in parts:
    m = MEMBER.match(p)
    print('  %r -> %s' % (p[:50], bool(m)))

