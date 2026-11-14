#!/usr/bin/env python3
# SP285: minimal repro of "const char *name(...)".
import re
s = 'const char *aead_extra_name(aead_extra_alg a);'
p = r'([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;'
m = re.search(p, s, re.S)
print('match:', bool(m))
if m:
    print('ret:', repr(m.group(1)), 'name:', repr(m.group(2)), 'params:', repr(m.group(3)))
# The ret group is non-greedy: "const char *" -- does it match?
p2 = r'([A-Za-z_][A-Za-z0-9_ *]*)'
print('ret group on "const char *":', re.fullmatch(p2, 'const char *'))

