#!/usr/bin/env python3
# SP288: the body contains the line.  FIELD.finditer(body) with re.M should
# match.  But the gate's FIELD has ^[ \t]* -- the line starts with 8 spaces,
# which [ \t]* matches.  Test FIELD.finditer on the exact body.
import re
FIELD = re.compile(
    r'^[ \t]*(?:AEAD_ALIGN\([^)]*\)\s*)?'
    r'(?P<type>(?:const\s+)?[A-Za-z_][A-Za-z0-9_]*)\s+(?P<ptr>\*?\s*)(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*;\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)
body = '\n    AEAD_ALIGN(AEAD_HMAC_SHA256_CTX_ALIGN)\n        uint8_t opaque[AEAD_HMAC_SHA256_CTX_BYTES];\n'
print('findall:', FIELD.findall(body))
for m in FIELD.finditer(body):
    print('  match:', repr(m.group(0)))

