#!/usr/bin/env python3
# SP288: FIELD matches the line standalone, but the gate's FIELD.finditer(body)
# misses it.  The body is extracted with [^}]* -- maybe the body is truncated
# BEFORE this field, so the line is not in `body`.  Check.
import io, os, re
ROOT = '/mnt/f/AEAD'
HDR = os.path.join(ROOT, 'include/aead')
STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
text = io.open(os.path.join(HDR, 'aead_kdf.h'), encoding='utf-8', errors='replace').read()
for m in STRUCT.finditer(text):
    st = m.group(3)
    if st != 'aead_hmac_sha256_ctx':
        continue
    body = m.group(2)
    print('body repr:', repr(body))
    print('body lines:', body.splitlines())

