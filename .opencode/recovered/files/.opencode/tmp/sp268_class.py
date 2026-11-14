#!/usr/bin/env python3
# SP268: classify the 10 detached enum comments -- group headers vs real drift.
import io, os, re

ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')

ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)

MEMBER = re.compile(
    r'^[ \t]*(?P<name>[A-Z][A-Z0-9_]*)\s*(?:=\s*(?P<value>[^,]+?))?\s*,?\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)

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
        for ln, line in enumerate(body.splitlines()):
            if '/*' in line and ln not in member_lines:
                s = line.strip()
                # A group header is short and has no '=' or ','.
                is_header = len(s) < 60 and '=' not in s and ',' not in s
                print('%-20s %-24s %s %s' % (
                    fn, m.group(3), 'HEADER' if is_header else 'OTHER', s[:60]))

