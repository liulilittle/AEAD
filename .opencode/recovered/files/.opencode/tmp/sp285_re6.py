#!/usr/bin/env python3
# SP285: the ret group matched only "const" -- why?
import re
s = 'const char *aead_extra_name(aead_extra_alg a);'
# The name group [a-z_][a-z0-9_]* cannot match "char" (starts lowercase, OK)...
# Wait: "const char *aead_extra_name" -- ret is non-greedy so it tries the
# SHORTEST match: "const" then name "char"?  But then "(" must follow "char"
# and it doesn't (there's " *aead_extra_name(").  So the engine backtracks and
# ret grows.  Let's see what it finally matches.
p = r'([A-Za-z_][A-Za-z0-9_ *]*?)\s+([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;'
for m in re.finditer(p, s, re.S):
    print('ret=%r name=%r params=%r' % (m.group(1), m.group(2), m.group(3)))
print('---')
# The problem: after ret="const char *", the next token is "aead_extra_name"
# which starts with a LOWERCASE letter -- but the name group is [a-z_]... OK.
# Hmm, but ret="const char *" ends with "*", and \s+ requires whitespace
# between ret and name -- there is none ("*aead_extra_name").  THAT is the bug:
# the ret group can end with "*" and then \s+ needs a space, but "*name" has none.
p2 = r'([A-Za-z_][A-Za-z0-9_ *]*?)\s*([a-z_][a-z0-9_]*)\s*\(([^;{]*?)\)\s*;'
print('with \\s* between ret and name:', bool(re.search(p2, s, re.S)))

