#!/usr/bin/env python3
# SP285: minimal repro of the DECL failure.
import re
s = 'AEAD_API const char *aead_extra_name(aead_extra_alg a);'
# Try matching "const char *name(...)" without the AEAD_API prefix.
p = r'([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;'
m = re.search(p, s, re.S)
print('no-prefix match:', bool(m))
if m:
    print('ret:', repr(m.group(1)), 'name:', repr(m.group(2)))
# Now with AEAD_API prefix.
p2 = r'(?:AEAD_API\s+)([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;'
m2 = re.search(p2, s, re.S)
print('with-prefix match:', bool(m2))
if m2:
    print('ret:', repr(m2.group(1)), 'name:', repr(m2.group(2)))

