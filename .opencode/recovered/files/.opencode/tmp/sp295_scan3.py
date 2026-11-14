#!/usr/bin/env python3
# SP295: do the multi-line comment continuation lines contain a member-like
# token (uppercase identifier followed by comma) that split_members() would
# miscount?  The continuation lines start with '*' -- do they match MEMBER?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
MEMBER = re.compile(
    r'^[ \t]*(?P<name>[A-Z][A-Z0-9_]*)\s*(?:=\s*(?P<value>[^,]+?))?\s*'
    r'(?:/\*\s*(?P<comment>.*?)\s*\*/)?[ \t]*,?[ \t]*$')
for fn in ('aead_common.h', 'aead_x509.h'):
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in ENUM.finditer(text):
        body = m.group(2)
        for i, line in enumerate(body.splitlines()):
            s = line.strip()
            if s.startswith('*'):
                if MEMBER.match(s):
                    print('%s :: %s :: line %d matches MEMBER: %r' % (fn, m.group(3), i, s[:60]))
print('done')

