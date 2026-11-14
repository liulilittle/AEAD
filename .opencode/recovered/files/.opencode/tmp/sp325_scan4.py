#!/usr/bin/env python3
# SP325: inspect aead_x509.c's TLS integration (verify_chain).
import io, os, re
p = '/mnt/f/AEAD/src/modes/aead_x509.c'
s = io.open(p, encoding='utf-8', errors='replace').read()
for i, line in enumerate(s.splitlines()):
    if re.search(r'(verify_chain|purpose|SSL_SERVER|tls)', line, re.I):
        print('  %4d: %s' % (i + 1, line.strip()[:100]))

