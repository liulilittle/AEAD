#!/usr/bin/env python3
# SP288: no multi-field lines in structs.  The FIELD blind spot is latent.
# But the AEAD_ALIGN \s* cross-line behaviour IS a real structural hazard:
# a match starting at an AEAD_ALIGN line records THAT line number, so a
# trailing comment on the FIELD line would be misreported as detached.
#
# Check: does the real tree have an AEAD_ALIGN field whose comment is on
# the field line (not the AEAD_ALIGN line)?
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
# Find all AEAD_ALIGN(...) lines and check the following line for a comment.
for fn in sorted(os.listdir(HDR)):
    if not fn.endswith('.h'):
        continue
    text = io.open(os.path.join(HDR, fn), encoding='utf-8', errors='replace').read()
    lines = text.splitlines()
    for i, line in enumerate(lines):
        if 'AEAD_ALIGN(' in line and i + 1 < len(lines):
            nxt = lines[i + 1]
            if '/*' in nxt:
                print('%s :: %d :: %s' % (fn, i + 2, nxt.strip()[:80]))

