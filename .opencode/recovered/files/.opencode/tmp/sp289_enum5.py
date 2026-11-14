#!/usr/bin/env python3
# SP289: no doc inlines aead_status -> the None header value is harmless
# today.  But it is a latent defect: a doc inlining aead_status would
# compare against None (crash or wrong result).  Check what the gate does
# when hdr[name] is None and a doc has the enum.
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
def strip_comments(t):
    return re.sub(r'/\*.*?\*/', '', t, flags=re.S)
ENUM = re.compile(
    r'typedef\s+enum\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
def resolve(members):
    out = {}
    nxt = 0
    for name, v in members.items():
        if v is None:
            out[name] = nxt
        else:
            m = re.match(r'^(\d+)$', v)
            if not m:
                return None
            out[name] = int(m.group(1))
        nxt = out[name] + 1
    return out
# simulate: hdr['aead_status'] = None; doc has aead_status with negative values
members = {'AEAD_ERR_INVALID_ARG': '-1', 'AEAD_ERR_NULL_PTR': '-2'}
got = resolve(members)
print('doc resolve:', got)
print('hdr value: None')
# the gate does: want = hdr[name] (None); if set(got) != set(want) -> TypeError
try:
    set(got) != set(None)
except TypeError as e:
    print('TypeError:', e)

