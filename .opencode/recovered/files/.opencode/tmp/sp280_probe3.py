#!/usr/bin/env python3
# SP280: clean probe -- macro-usage empty reason (append, not replace).
import io, os, re, subprocess, tempfile, shutil

ROOT = '/mnt/f/AEAD'

fix = tempfile.mkdtemp(prefix='sp280d-', dir=os.path.join(ROOT, '.opencode/tmp'))
os.makedirs(os.path.join(fix, 'include/aead'), exist_ok=True)
os.makedirs(os.path.join(fix, 'src'), exist_ok=True)
io.open(os.path.join(fix, 'include/aead/h.h'), 'w').write('#define AEAD_X 1\n')

txt = io.open(os.path.join(ROOT, 'scripts/check-doc-macro-usage.py'), encoding='utf-8').read()
mut = txt.replace("ROOT = '/mnt/f/AEAD'", "ROOT = %r" % fix)
# Insert an empty-reason entry into the existing WHITELIST (keep all others).
mut = mut.replace(
    "    'AEAD_TLS_HS_MSG_HELLO_REQUEST':\n"
    "        'handshake message type 0; completes the AEAD_TLS_HS_MSG_* set',\n"
    "}",
    "    'AEAD_TLS_HS_MSG_HELLO_REQUEST':\n"
    "        'handshake message type 0; completes the AEAD_TLS_HS_MSG_* set',\n"
    "    'AEAD_X': '',\n"
    "}")
io.open(os.path.join(fix, 'gate.py'), 'w', encoding='utf-8', newline='').write(mut)
r = subprocess.run(['python3', os.path.join(fix, 'gate.py')], capture_output=True, text=True, timeout=60)
print('=== macro-usage: WHITELIST entry with EMPTY reason ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().replace('\n', '\n          '))
shutil.rmtree(fix)
r = subprocess.run(['python3', os.path.join(fix, 'gate.py')], capture_output=True, text=True, timeout=60)
print('=== macro-usage: WHITELIST entry with EMPTY reason ===')
print('  rc=%d' % r.returncode)
print('  stdout:', r.stdout.strip().replace('\n', '\n          '))
shutil.rmtree(fix)

