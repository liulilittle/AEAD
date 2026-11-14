#!/usr/bin/env python3
# SP336: does gen-kats.py fail closed when AEAD_DOCS is missing?
import subprocess, os
ROOT = '/mnt/f/AEAD'
env = dict(os.environ)
env['AEAD_DOCS'] = '/nonexistent/aead-docs'
r = subprocess.run(['python3', 'scripts/gen-kats.py'], capture_output=True,
                   text=True, timeout=60, cwd=ROOT, env=env)
print('rc=%d' % r.returncode)
print('--- stdout ---')
print(r.stdout[:500])
print('--- stderr ---')
print(r.stderr[:500])

