#!/usr/bin/env python3
# SP298: line 341 (#define) is directly below the comment (line 340 ends */),
# and line 342 is blank, line 343 is the declaration.  The gate's rule: skip
# the blank line, then skip the #define run (comment directly above) -> the
# declaration is covered.  Correct.
# My probe's "blank above #define" was about the DECLARATION being preceded by
# blank + #define, which is a different shape.  No defect.
#
# Next: check-doc-enum-comments.py's `headers` (group headers) vs
# check-doc-field-comments.py's `gaps` -- both are reports.  Any truncation?
# Already checked gaps (SP296).  Check headers.
import subprocess
r = subprocess.run(['python3', '/mnt/f/AEAD/scripts/check-doc-enum-comments.py'],
                   capture_output=True, text=True, timeout=300)
for line in r.stdout.splitlines():
    if 'group headers' in line:
        print('  ' + line.strip())

