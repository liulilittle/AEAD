#!/usr/bin/env python3
# SP287: member_lines is empty -- MEMBER.match fails on the member part.
# The part is "    AEAD_TLS_STATUS_OK = 0" -- the value group [^,]+? is
# non-greedy and the pattern's trailing ',?' is optional, so " = 0" should
# match value="0".  Test directly.
import re
MEMBER = re.compile(
    r'^[ \t]*(?P<name>[A-Z][A-Z0-9_]*)\s*(?:=\s*(?P<value>[^,]+?))?\s*'
    r'(?:/\*\s*(?P<comment>.*?)\s*\*/)?[ \t]*,?[ \t]*$',
    re.M)
for s in ['    AEAD_TLS_STATUS_OK = 0',
          '    AEAD_TLS_STATUS_OK = 0,',
          'AEAD_TLS_STATUS_OK = 0',
          'AEAD_TLS_STATUS_OK']:
    m = MEMBER.match(s)
    print('%r -> %s  %s' % (s, bool(m), m.groupdict() if m else ''))

