#!/usr/bin/env python3
# SP285: why does "const char *aead_extra_name(...)" fail?
import re
s = 'const char *aead_extra_name(aead_extra_alg a);'
# The ret group is non-greedy and the name group is [a-z_]... -- "aead_extra_name" is fine.
# The params group [^;{]*? is non-greedy too.  Try greedy params.
p = r'([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*)\)\s*;'
print('greedy params:', bool(re.search(p, s, re.S)))
# Try: the issue is the name must be followed by ( -- "aead_extra_name(" is fine.
# Test step by step.
p2 = r'([A-Za-z_][A-Za-z0-9_ *]*?)\s+'
m = re.match(p2, s)
print('ret+space:', repr(m.group(1)) if m else None)

