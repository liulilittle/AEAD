#!/usr/bin/env python3
# SP268: enum comments NOT on a member line -- group header vs real drift.
# A group header is a standalone /* ... */ line that introduces the members
# below it.  A real drift is a comment that documents a member but sits on
# its own line (detached from the member it describes).
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

MEMBER = re.compile(
    r'^[ \t]*(?P<name>[A-Z][A-Z0-9_]*)\s*(?:=\s*(?P<value>[^,]+?))?\s*,?\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)

# A comment line that opens a block comment spanning several lines.
OPENER = re.compile(r'/\*(?!\s*\*)')

suspect = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    t = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in ENUM.finditer(t):
        body = m.group(2)
        member_lines = set()
        for mm in MEMBER.finditer(body):
            if mm.group('comment'):
                member_lines.add(body.count('\n', 0, mm.start()))
        lines = body.splitlines()
        for ln, line in enumerate(lines):
            if '/*' not in line or ln in member_lines:
                continue
            # Is this the start of a multi-line comment?
            if line.count('/*') > line.count('*/'):
                continue
            s = line.strip()
            # A group header is a standalone comment; a drift is one that
            # names a member-like identifier.
            if re.search(r'\b[A-Z][A-Z0-9_]{3,}\b', s.replace('/*', '').replace('*/', '')):
                suspect.append((fn, m.group(3), s[:70]))

print('=== enum comment lines naming a member-like identifier: %d ===' % len(suspect))
for fn, st, s in suspect:
    print('  %-22s %-28s %s' % (fn, st, s))

