#!/usr/bin/env python3
# SP293: the gate DOES see block 4 differing.  But the real tree PASSES --
# so quickstart must be whitelisted?  No, WHITELIST only has
# docs/api/aead_tls_handshake.  Run the gate to see.
import subprocess
r = subprocess.run(['python3', '/mnt/f/AEAD/scripts/check-doc-pair-consistency.py'],
                   capture_output=True, text=True, timeout=300)
print('rc:', r.returncode)
print(r.stdout[-600:])

