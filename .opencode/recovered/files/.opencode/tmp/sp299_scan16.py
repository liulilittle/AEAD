#!/usr/bin/env python3
# SP299: MUTANT C applied, yet b.sh --jobs = positive_int.
# The token loop must be adding "''" to vals, then `if vals:` -> enum {''}.
# But result is positive_int.  So the enum branch is NOT taken even with vals.
# Maybe the `continue` after the enum branch is missing, or the numeric guard
# comes FIRST?  Re-read the current source order.
import io
p = '/mnt/f/AEAD/scripts/check-doc-values.py'
s = io.open(p, encoding='utf-8', newline='').read()
i = s.find('cm = re.search')
print(s[i:i+900])

