#!/usr/bin/env python3
# SP288: the "comment lines wrongly skipped" are FALSE alarms from my probe:
# a FIELD match that starts on a PREVIOUS field line and ends on the current
# line (because the previous field's pattern consumed the newline via \s*).
# The line number recorded is the match START, which is the previous line.
# So the current line's comment IS in field_comment_lines only if a match
# STARTED there -- which is correct for a trailing comment on that line.
#
# The real defect: FIELD's ^[ \t]* prefix with re.M matches at a line start,
# but the AEAD_ALIGN group's \s* can cross newlines, so a match can start at
# an AEAD_ALIGN line and end at the field line.  That is CORRECT (the field
# is the AEAD_ALIGN-prefixed field).  The recorded line number is the
# AEAD_ALIGN line, not the field line -- but the field line is the one with
# the comment, and the gate checks '/*' in line at ln in field_comment_lines.
# If the comment is on the FIELD line (not the AEAD_ALIGN line), the gate
# would NOT skip it -> false detached.  But the gate PASSES, so this does not
# happen in the real tree.
#
# Conclusion: the AEAD_ALIGN \s* cross-line behaviour is benign for the
# current tree, but it is a latent defect (a field with a trailing comment
# after an AEAD_ALIGN prefix would be misreported).
#
# Verify: does any AEAD_ALIGN-prefixed field have a trailing comment?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
FIELD = re.compile(
    r'^[ \t]*(?:AEAD_ALIGN\([^)]*\)\s*)?'
    r'(?P<type>(?:const\s+)?[A-Za-z_][A-Za-z0-9_]*)\s+(?P<ptr>\*?\s*)(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*;\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)
STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    for m in STRUCT.finditer(text):
        body = m.group(2)
        for mm in FIELD.finditer(body):
            if 'AEAD_ALIGN' in mm.group(0) and mm.group('comment'):
                print('%s :: %s :: %s' % (fn, m.group(3), mm.group(0).strip()[:80]))

