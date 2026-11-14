#!/usr/bin/env python3
# SP290: verify the gate PASSES today and the examples/ omission is the only
# gap.  Also check check-doc-macro-values.py for expression values.
import subprocess
r = subprocess.run(['python3', '/mnt/f/AEAD/scripts/check-doc-macro-usage.py'],
                   capture_output=True, text=True, timeout=300)
print('rc:', r.returncode)
print(r.stdout[-400:])

