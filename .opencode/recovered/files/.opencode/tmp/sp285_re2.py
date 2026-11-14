#!/usr/bin/env python3
# SP285: trace the DECL failure on "AEAD_API const char *aead_extra_name(...)".
import re
# The prefix group consumes AEAD_API, then const, leaving "char *" as ret.
# But ret requires [A-Za-z_]... and the name must be [a-z_]... -- "char *" has
# a space+star.  Test each prefix.
pats = [
    r'(?:AEAD_API\s+|static\s+|inline\s+|extern\s+|const\s+)*'
    r'([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
    r'(?:AEAD_API\s+)([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;',
]
s = 'AEAD_API const char *aead_extra_name(aead_extra_alg a);'
for p in pats:
    print(bool(re.search(p, s, re.S)), repr(p[:50]))
# The issue: ret group is non-greedy and the prefix consumed "const".
# Try: prefix does NOT include const.
p2 = r'(?:AEAD_API\s+|static\s+|inline\s+|extern\s+)*([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;'
print('without const prefix:', bool(re.search(p2, s, re.S)))

