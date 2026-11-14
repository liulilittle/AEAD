#!/usr/bin/env python3
# SP287: MEMBER misses 12 members in aead_pq_slhdsa_alg because each line
# has TWO members.  But does the gate CARE?  The gate's purpose is comment
# placement: a member's comment must be on the member's own line.  A member
# with no comment is not a drift.  So missing members only matters if a
# missed member HAS a comment.
#
# Check: do any of the 12 missed members have a comment?  If not, the
# blind spot is harmless for THIS gate's purpose.
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
MEMBER = re.compile(
    r'^[ \t]*(?P<name>[A-Z][A-Z0-9_]*)\s*(?:=\s*(?P<value>[^,]+?))?\s*,?\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)
ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
text = io.open(os.path.join(HDR, 'aead_pq_slhdsa.h'), encoding='utf-8', errors='replace').read()
for m in ENUM.finditer(text):
    body = m.group(2)
    for ln, line in enumerate(body.splitlines()):
        s = line.strip()
        if 'AEAD_PQ_SLHDSA_SHA2_128S' in s or 'AEAD_PQ_SLHDSA_SHA2_128F' in s:
            print('%4d: %s' % (ln, s[:80]))

