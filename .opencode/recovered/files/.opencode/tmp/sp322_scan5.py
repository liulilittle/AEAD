#!/usr/bin/env python3
# SP322: inspect test_tls_handshake.c's version gate test (line 472).
import io, os
p = '/mnt/f/AEAD/tests/api/test_tls_handshake.c'
s = io.open(p, encoding='utf-8', errors='replace').read()
lines = s.splitlines()
for i in range(468, 500):
    if i < len(lines):
        print('%4d: %s' % (i + 1, lines[i][:100]))

