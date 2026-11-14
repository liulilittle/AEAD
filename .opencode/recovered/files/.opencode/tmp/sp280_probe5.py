#!/usr/bin/env python3
# SP280: verify empty-reason detection against the REAL tree by appending a
# fake whitelisted macro that IS defined in the real headers.
import io, os, re, subprocess, tempfile, shutil

ROOT = '/mnt/f/AEAD'

fix = tempfile.mkdtemp(prefix='sp280f-', dir=os.path.join(ROOT, '.opencode/tmp'))
# Copy the real tree's include/ and src/ into the fixture.
shutil.copytree(os.path.join(ROOT, 'include'), os.path.join(fix, 'include'))
shutil.copytree(os.path.join(ROOT, 'src'), os.path.join(fix, 'src'))
shutil.copytree(os.path.join(ROOT, 'tests'), os.path.join(fix, 'tests'))
shutil.copytree(os.path.join(ROOT, 'bench'), os.path.join(fix, 'bench'))
shutil.copytree(os.path.join(ROOT, 'docs'), os.path.join(fix, 'docs'))
shutil.copytree(os.path.join(ROOT, 'scripts'), os.path.join(fix, 'scripts'))

txt = io.open(os.path.join(ROOT, 'scripts/check-doc-macro-usage.py'), encoding='utf-8').read()
mut = txt.replace("ROOT = '/mnt/f/AEAD'", "ROOT = %r" % fix)
# Append an empty-reason entry for a real, unused macro.
old = (
    "    'AEAD_TLS_HS_MSG_HELLO_REQUEST':\n"
    "        'handshake message type 0; completes the AEAD_TLS_HS_MSG_* set',\n"
    "}"
)
new = (
    "    'AEAD_TLS_HS_MSG_HELLO_REQUEST':\n"
    "        'handshake message type 0; completes the AEAD_TLS_HS_MSG_* set',\n"
    "    'AEAD_TLS_HRR_RANDOM_BYTES': '',\n"
    "}"
)
assert old in mut
mut = mut.replace(old, new)
io.open(os.path.join(fix, 'gate.py'), 'w', encoding='utf-8', newline='').write(mut)
r = subprocess.run(['python3', os.path.join(fix, 'gate.py')], capture_output=True, text=True, timeout=120)
print('=== real tree + one empty reason ===')
print('  rc=%d' % r.returncode)
print('  stdout tail:', r.stdout.strip().splitlines()[-4:])
shutil.rmtree(fix)

