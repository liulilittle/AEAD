import io, os, re

ROOT = '/mnt/f/AEAD'
for name in ['docs/build.md', 'docs/perf-floor-gate.md']:
    p = os.path.join(ROOT, name)
    s = io.open(p, encoding='utf-8', errors='replace').read()
    lines = s.splitlines()
    print('=== %s (%d lines) ===' % (name, len(lines)))
    inb = False
    lang = ''
    for i, ln in enumerate(lines):
        m = re.match(r'^```(\w*)\s*$', ln)
        if m:
            if not inb:
                inb, lang = True, m.group(1)
            else:
                inb = False
            continue
        if inb and lang in ('bash', 'sh', 'shell', 'console', ''):
            print('  %4d [%s] %s' % (i+1, lang or '-', ln[:105]))
    print()

