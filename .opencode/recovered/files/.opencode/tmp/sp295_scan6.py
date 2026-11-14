#!/usr/bin/env python3
# SP295: the gate SKIPS lines starting with '/*' or '*' (the `if not s or
# s.startswith('/*') or s.startswith('*'): continue` guard) -- so the
# multi-line comment continuation lines are skipped.  Good.
# But what about a multi-line comment whose continuation line does NOT start
# with '*'?  E.g.:
#   /* foo
#      bar, baz */
# The 'bar, baz' line does not start with '/*' or '*' -> it is processed by
# split_members -> split at the comma -> parts 'bar' and 'baz' -> MEMBER?
# MEMBER requires ^[A-Z][A-Z0-9_]*$ -- 'bar' is lowercase -> no match.
# But 'BAZ' would match -> miscounted.
# Check: does any enum body have a continuation line NOT starting with '*'?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in ENUM.finditer(text):
        body = m.group(2)
        lines = body.splitlines()
        in_comment = False
        for i, line in enumerate(lines):
            s = line.strip()
            if '/*' in s and '*/' not in s:
                in_comment = True
                continue
            if in_comment:
                if '*/' in s:
                    in_comment = False
                elif not s.startswith('*'):
                    print('%s :: %s :: line %d: continuation not starting with *: %r' % (
                        fn, m.group(3), i, s[:60]))
print('done')

