import io, os, glob, re

ROOT = '/mnt/f/AEAD'
# Enumerate the docs and classify the executable-looking claims.
docs = sorted(glob.glob(os.path.join(ROOT, 'docs', '**', '*.md'), recursive=True))
print('=== docs/*.md: %d files ===' % len(docs))
for p in docs:
    rel = os.path.relpath(p, ROOT)
    print('  %-58s %5d lines' % (rel, io.open(p, encoding='utf-8', errors='replace').read().count('\n')))

# Also the top-level markdown (README, AGENTS, RULES are convention, not docs).
top = sorted(glob.glob(os.path.join(ROOT, '*.md')))
print()
print('=== top-level *.md: %d ===' % len(top))
for p in top:
    print('  %s' % os.path.basename(p))

# Collect fenced bash blocks from docs/.
print()
print('=== fenced bash/shell blocks in docs/ ===')
total_blocks = 0
for p in docs:
    s = io.open(p, encoding='utf-8', errors='replace').read()
    lines = s.splitlines()
    inb = False
    lang = ''
    n = 0
    for ln in lines:
        m = re.match(r'^```(\w*)\s*$', ln)
        if m:
            if not inb:
                inb = True
                lang = m.group(1)
            else:
                inb = False
            continue
        if inb and lang in ('bash', 'sh', 'shell', 'console', ''):
            n += 1
    if n:
        total_blocks += n
        print('  %-58s %d command line(s)' % (os.path.relpath(p, ROOT), n))
print('  total command lines: %d' % total_blocks)

