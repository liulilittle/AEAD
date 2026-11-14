#!/usr/bin/env python3
# SP287: MEMBER matches.  So the gate's member_lines must be populated...
# unless the gate file on disk differs from what I think.  Print the gate's
# actual member_lines logic.
import io
p = '/mnt/f/AEAD/scripts/check-doc-enum-comments.py'
lines = io.open(p, encoding='utf-8', errors='replace').read().splitlines()
for i in range(78, 106):
    print('%4d: %s' % (i + 1, lines[i]))

