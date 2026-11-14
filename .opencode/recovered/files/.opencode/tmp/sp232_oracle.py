import io, re
p = '/mnt/f/AEAD/tests/api/tls_legacy_oracle.c'
s = io.open(p, encoding='utf-8', errors='replace').read()
lines = s.splitlines()
print('--- tag prints:')
for i, l in enumerate(lines, 1):
    if re.search(r'printf\("%s="|emit|tag', l):
        print('  %d: %s' % (i, l.rstrip()[:130]))
print('--- argv handling:')
for i, l in enumerate(lines, 1):
    if 'argv' in l or 'argc' in l:
        print('  %d: %s' % (i, l.rstrip()[:130]))

