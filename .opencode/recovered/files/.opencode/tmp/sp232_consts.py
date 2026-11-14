import io, re
p = '/mnt/f/AEAD/tests/api/test_tls_handshake.c'
s = io.open(p, encoding='utf-8', errors='replace').read()
print('--- fin_s / fin_c usages:')
for i, l in enumerate(s.splitlines(), 1):
    if 'tls10_fin_s' in l or 'tls10_fin_c' in l:
        print('  %d: %s' % (i, l.rstrip()[:120]))
print('--- msg type constants:')
for m in re.finditer(r'#define\s+(AEAD_TLS_HS_MSG_\w+)\s+(\S+)', s):
    print('  %s = %s' % (m.group(1), m.group(2)))
print('--- also from headers:')
import subprocess

