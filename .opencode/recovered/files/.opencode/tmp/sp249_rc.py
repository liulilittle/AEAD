#!/usr/bin/env python3
import subprocess, sys
r = subprocess.run([sys.executable, 'scripts/check-doc-pair-consistency.py'],
                   capture_output=True, text=True, timeout=120, cwd='/mnt/f/AEAD')
print('rc=%d' % r.returncode)
print(r.stdout.strip())

