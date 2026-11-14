import io
import re

FILES = ['src/x86/md5_avx2.c', 'src/x86/sm3_avx2.c',
         'src/x86/seed_gfni_body.inc']

pat = re.compile(r'\((const )?(__m(?:128|256|512)i) \*\)')


def fix(text):
    out = []
    pos = 0
    n = 0
    for m in pat.finditer(text):
        tail = text[m.end():m.end() + 10]
        if tail.startswith('(void *)') or tail.startswith('(const void *)'):
            continue
        out.append(text[pos:m.start()])
        prefix = m.group(1) or ''
        out.append('(%s%s *)(%svoid *)'
                   % (prefix, m.group(2), prefix))
        pos = m.end()
        n += 1
    out.append(text[pos:])
    return ''.join(out), n


for p in FILES:
    s = io.open(p, encoding='utf-8', newline='').read()
    new, n = fix(s)
    if n:
        io.open(p, 'w', encoding='utf-8', newline='').write(new)
    print('rewrote %2d cast(s) in %s' % (n, p))

