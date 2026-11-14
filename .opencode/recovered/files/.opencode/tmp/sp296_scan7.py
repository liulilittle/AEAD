#!/usr/bin/env python3
# SP296: only 1 case, handled correctly.  Next: check-doc-field-comments.py's
# `gaps` report -- it lists up to 6 missing fields (miss[:6]).  A struct with
# more than 6 un-commented fields truncates the list.  Is that a defect?
# The report is informational (not a failure), so truncation is acceptable.
# Check the real tree's gaps.
import subprocess
r = subprocess.run(['python3', '/mnt/f/AEAD/scripts/check-doc-field-comments.py'],
                   capture_output=True, text=True, timeout=300)
print('rc:', r.returncode)
for line in r.stdout.splitlines():
    if 'missing:' in line:
        print('  ' + line.strip()[:100])

