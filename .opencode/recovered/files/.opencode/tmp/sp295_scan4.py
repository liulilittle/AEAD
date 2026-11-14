#!/usr/bin/env python3
# SP295: no continuation line matches MEMBER.  But the gate's split_members()
# runs PER LINE and its in_comment state is per-line -- a multi-line comment's
# continuation lines are not marked in_comment, so a ',' inside the comment
# would split the line.  Check: do any continuation lines contain a comma?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
for fn in ('aead_common.h', 'aead_x509.h'):
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in ENUM.finditer(text):
        body = m.group(2)
        lines = body.splitlines()
        in_comment = False
        for i, line in enumerate(lines):
            was = in_comment
            if '/*' in line and '*/' not in line:
                in_comment = True
            elif in_comment and '*/' in line:
                in_comment = False
            if was or in_comment:
                if ',' in line:
                    print('%s :: %s :: line %d (in_comment) has comma: %r' % (
                        fn, m.group(3), i, line.strip()[:70]))
print('done')

