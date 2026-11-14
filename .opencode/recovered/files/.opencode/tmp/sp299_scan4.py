#!/usr/bin/env python3
# SP299: why does --only map to positive_int?
# The numeric guard regex: r'\$\{?VAR\}?[^\n]*\-eq|\-le|...' -- note the
# alternation precedence: '\$\{?VAR\}?[^\n]*\-eq' OR '\-le' OR '\-ge' ...
# The '\-le|\-ge|\-gt|\-lt' branches are NOT anchored to VAR!  So ANY
# occurrence of '-le', '-ge', '-gt', '-lt' anywhere in the script matches,
# regardless of which variable they test.
import io, re
p = '/mnt/f/AEAD/scripts/qemu-matrix.sh'
txt = io.open(p, encoding='utf-8', errors='replace').read()
var = 'ONLY_PATTERN'
# demonstrate the precedence bug
pat = r'\$\{?%s\}?[^\n]*\-eq|\-le|\-ge|\-gt|\-lt' % re.escape(var)
m = re.search(pat, txt)
print('match for var=%s -> %r' % (var, m.group(0) if m else None))
print('line:', txt[m.start():m.start()+60].split(chr(10))[0] if m else '')
# find where -le/-ge/-gt/-lt occur
for i, line in enumerate(txt.splitlines()):
    if re.search(r'\-(le|ge|gt|lt)\b', line):
        print('  guard at %4d: %s' % (i + 1, line.strip()[:80]))
        break

