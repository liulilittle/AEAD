import io
import os
import re

NL_FILES = [
    'src/x86/idea_avx2.c',
    'src/x86/idea_avx512.c',
    'src/x86/rc2_avx2.c',
    'src/x86/rc4_avx2.c',
    'src/x86/seed_gfni_body.inc',
    'src/x86/rc2_body.inc',
]

for p in NL_FILES:
    s = io.open(p, encoding='utf-8', newline='').read()
    if s.endswith('\n'):
        print('newline ok   ', p)
        continue
    io.open(p, 'w', encoding='utf-8', newline='').write(s + '\n')
    print('newline added', p)

CAST_FILES = ['src/x86/md5_avx2.c', 'src/x86/sm3_avx2.c',
              'src/x86/seed_gfni_body.inc']
pat = re.compile(r'\((const )?(__m(?:128|256|512)i) \*\)(?!\()')

for p in CAST_FILES:
    s = io.open(p, encoding='utf-8', newline='').read()
    new, n = pat.subn(lambda m: '(%s%s *)(%svoid *)'
                      % (m.group(1) or '', m.group(2), m.group(1) or ''), s)
    if n:
        io.open(p, 'w', encoding='utf-8', newline='').write(new)
    print('casts rewritten %2d %s' % (n, p))

