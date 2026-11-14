import io, os, re

ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'docs', 'performance.md')
s = io.open(p, encoding='utf-8', errors='replace').read()
lines = s.splitlines()
print('=== %s (%d lines) ===' % (os.path.basename(p), len(lines)))

# Command-like lines and script references.
inb = False
lang = ''
cmds = []
for i, ln in enumerate(lines):
    m = re.match(r'^```(\w*)\s*$', ln)
    if m:
        if not inb:
            inb, lang = True, m.group(1)
        else:
            inb = False
        continue
    if inb and lang in ('bash', 'sh', 'shell', 'console', ''):
        cmds.append((i+1, ln))

print('command lines: %d' % len(cmds))
for i, ln in cmds[:40]:
    print('  %4d  %s' % (i, ln[:105]))

# Script references anywhere in the doc.
refs = sorted(set(re.findall(r'scripts/[\w./-]+\.(?:sh|py|ps1)', s)))
print()
print('script references (%d):' % len(refs))
missing = []
for r in refs:
    ok = os.path.exists(os.path.join(ROOT, r))
    print('  %-46s %s' % (r, 'present' if ok else '*** MISSING ***'))
    if not ok:
        missing.append(r)
print('missing: %d' % len(missing))

