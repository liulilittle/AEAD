#!/usr/bin/env python3
# SP285: why does DECL miss "AEAD_API const char *aead_extra_name(...)"?
import re
DECL = re.compile(
    r'(?:AEAD_API\s+|static\s+|inline\s+|extern\s+|const\s+)*'
    r'([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
    re.S)
s = 'AEAD_API const char *aead_extra_name(aead_extra_alg a);'
m = DECL.search(s)
print('match:', bool(m))
if m:
    print('ret:', repr(m.group(1)))
    print('name:', repr(m.group(2)))
    print('params:', repr(m.group(3)))

