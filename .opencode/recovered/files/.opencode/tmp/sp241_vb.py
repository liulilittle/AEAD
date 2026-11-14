import io, os, re

ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'docs', 'build', 'VERIFICATION_BUILD.md')
s = io.open(p, encoding='utf-8', errors='replace').read()
lines = s.splitlines()
print('=== %s : %d lines ===' % (os.path.basename(p), len(lines)))
print()
# Headings
print('=== headings ===')
for i, ln in enumerate(lines):
    if ln.startswith('#'):
        print('  %4d  %s' % (i+1, ln[:90]))
print()
# Fenced blocks with their first line
print('=== fenced blocks ===')
inb = False
lang = ''
start = 0
for i, ln in enumerate(lines):
    m = re.match(r'^```(\w*)\s*$', ln)
    if m:
        if not inb:
            inb, lang, start = True, m.group(1), i + 1
        else:
            inb = False
            first = lines[start].strip() if start < len(lines) else ''
            print('  %4d-%4d  lang=%-6s  first: %s' % (start+1, i, lang or '(none)', first[:80]))

