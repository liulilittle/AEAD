import io, os, re, glob

ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'docs', 'build', 'VERIFICATION_BUILD.md')
s = io.open(p, encoding='utf-8', errors='replace').read()
lines = s.splitlines()

# Collect the invocation commands (bash/powershell/cmd fences that start a run).
cmds = []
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
    if inb and lang in ('bash', 'powershell', 'cmd'):
        for piece in ln.split('&&'):
            piece = piece.strip()
            if not piece:
                continue
            cmds.append((i+1, lang, piece))

print('=== invocation lines in VERIFICATION_BUILD.md ===')
for ln_no, lang, c in cmds:
    print('  %4d [%s] %s' % (ln_no, lang, c[:110]))
print()

# What flags does each referenced script actually accept?
print('=== accepted flags per referenced script ===')
referenced = set()
for _, _, c in cmds:
    for m in re.finditer(r'([\w./-]+\.(?:sh|ps1|bat|py))', c):
        referenced.add(m.group(1))
for r in sorted(referenced):
    base = os.path.basename(r)
    path = os.path.join(ROOT, 'scripts', base)
    if not os.path.exists(path):
        print('  %-34s *** NOT FOUND ***' % base)
        continue
    txt = io.open(path, encoding='utf-8', errors='replace').read()
    flags = sorted(set(re.findall(r'--[a-z][a-z0-9-]+', txt)))
    print('  %-34s %s' % (base, ' '.join(flags)[:150]))

