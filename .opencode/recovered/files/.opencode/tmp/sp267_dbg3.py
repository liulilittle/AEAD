import io, os, re

ROOT = '/mnt/f/AEAD'
t = io.open(os.path.join(ROOT, 'include/aead/aead_tls.h'), encoding='utf-8',
           errors='replace').read()
STRUCT = re.compile(
    r'typedef\s+struct\s*([A-Za-z_][A-Za-z0-9_]*)?\s*\{([^}]*)\}\s*([A-Za-z_][A-Za-z0-9_]*)\s*;',
    re.S)
FIELD = re.compile(
    r'^[ \t]*(?:(?P<type>[A-Za-z_][A-Za-z0-9_]*)\s+)?(?P<ptr>\*?\s*)?(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*;\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*$',
    re.M)

for m in STRUCT.finditer(t):
    if m.group(3) != 'aead_tls_suite_info':
        continue
    body = m.group(2)
    print('body lines:')
    for i, l in enumerate(body.splitlines()):
        print('  %d: %r' % (i, l[:60]))
    print()
    for mm in FIELD.finditer(body):
        print('  field=%-12s comment=%r start=%d' % (
            mm.group('name'), mm.group('comment'), mm.start()))

