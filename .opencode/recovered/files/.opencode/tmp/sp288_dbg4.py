#!/usr/bin/env python3
# SP288: the gate PASSES -- so the AEAD_ALIGN line is not reported detached.
# Why?  The gate's detached loop checks lines with '/*' in them.  The
# AEAD_ALIGN line has no '/*', so it is not a candidate.  The FIELD match
# starts at the AEAD_ALIGN line, so field_comment_lines contains the
# AEAD_ALIGN line number -- but that line has no '/*', so no false detached.
#
# The real question: is the FIELD match's line number wrong in a way that
# matters?  It matters only if a line with '/*' is skipped because its number
# is in field_comment_lines.  Check: does any AEAD_ALIGN line coincide with
# a comment line number?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
FIELD = re.compile(
    r'^[ \t]*(?:AEAD_ALIGN\([^)]*\)\s*)?'
    r'(?P<type>(?:const\s+)?[A-Za-z_][A-Za-z0-9_]*)\s+(?P<ptr>\*?\s*)(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*;\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)
problems = []
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in STRUCT.finditer(text):
        body = m.group(2)
        lines = body.splitlines()
        matched = set()
        for mm in FIELD.finditer(body):
            matched.add(body.count('\n', 0, mm.start()))
        for ln, line in enumerate(lines):
            if '/*' in line and ln in matched:
                problems.append((fn, m.group(3), ln, line.strip()[:60]))
print('=== comment lines wrongly skipped: %d ===' % len(problems))
for fn, st, ln, s in problems[:10]:
    print('  %-22s %-28s %-4d %s' % (fn, st, ln, s))

