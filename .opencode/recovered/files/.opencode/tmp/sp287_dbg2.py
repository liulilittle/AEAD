#!/usr/bin/env python3
# SP287: MEMBER matches the member part.  So why does the gate still report
# the comment as detached?  The member_lines set must not contain the line.
# The gate's drift loop skips lines where ln in member_lines.  Check whether
# member_lines is populated for this line.
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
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
text = io.open(os.path.join(HDR, 'aead_tls.h'), encoding='utf-8', errors='replace').read()
ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
for m in ENUM.finditer(text):
    body = m.group(2)
    member_lines = set()
    for ln, line in enumerate(body.splitlines()):
        s = line.strip()
        if not s or s.startswith('/*') or s.startswith('*'):
            continue
        for part in split_members(line):
            ps = part.strip()
            if not ps:
                continue
            if ps.startswith('/*') and ps.endswith('*/'):
                continue
            mm = MEMBER.match(part)
            if not mm:
                continue
            if mm.group('comment'):
                member_lines.add(ln)
    # Now check the drift loop
    for ln, line in enumerate(body.splitlines()):
        if '/*' not in line or ln in member_lines:
            continue
        if line.count('/*') > line.count('*/'):
            continue
        s = line.strip()
        if 'AEAD_' in s:
            print('DRIFT line %d: %s' % (ln, s[:70]))
            print('  member_lines has it?', ln in member_lines)

