#!/usr/bin/env python3
# SP288: why does FIELD miss "uint8_t opaque[AEAD_HMAC_SHA256_CTX_BYTES];"?
# The FIELD pattern's array group is \[[^\]]*\] -- the macro value contains
# no ']' so it should match.  Test directly.
import re
FIELD = re.compile(
    r'^[ \t]*(?:AEAD_ALIGN\([^)]*\)\s*)?'
    r'(?P<type>(?:const\s+)?[A-Za-z_][A-Za-z0-9_]*)\s+(?P<ptr>\*?\s*)(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*;\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)
for s in ['    uint8_t opaque[AEAD_HMAC_SHA256_CTX_BYTES];',
          '    uint8_t opaque[32];',
          '    uint8_t opaque[AEAD_HMAC_SHA256_CTX_BYTES]; /* ctx */']:
    m = FIELD.match(s)
    print('%r -> %s %s' % (s[:60], bool(m), m.groupdict() if m else ''))

