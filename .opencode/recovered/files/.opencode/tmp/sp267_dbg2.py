import io, os, re

ROOT = '/mnt/f/AEAD'
t = io.open(os.path.join(ROOT, 'include/aead/aead.h'), encoding='utf-8',
           errors='replace').read()
i = t.find('typedef struct aead_alg_info')
body = t[i:t.find('} aead_alg_info;')]

FIELD = re.compile(
    r'^[ \t]*(?:(?P<type>[A-Za-z_][A-Za-z0-9_]*)\s+)?(?P<ptr>\*?\s*)?(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]*\])?\s*(?:/\*\s*(?P<comment>.*?)\s*\*/)?\s*;',
    re.M)

print('matches:')
for m in FIELD.finditer(body):
    print('  type=%r name=%r comment=%r' % (m.group('type'), m.group('name'), m.group('comment')))

