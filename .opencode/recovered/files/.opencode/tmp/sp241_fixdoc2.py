import io, os

ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'docs', 'build', 'VERIFICATION_BUILD.md')
s = io.open(p, encoding='utf-8', newline='').read()

old = "== vcvars: C:\\Program Files (x86)\\Microsoft Visual Studio\\18\\BuildTools\\VC\\Auxiliary\\Build\\vcvars64.bat"
new = "== vcvars: C:\\Program Files\\Microsoft Visual Studio\\2022\\Enterprise\\VC\\Auxiliary\\Build\\vcvars64.bat"

if old in s:
    s = s.replace(old, new)
    io.open(p, 'w', encoding='utf-8', newline='').write(s)
    print('sample vcvars line corrected')
else:
    print('PATTERN NOT FOUND')

# Any other stale 18\BuildTools references?
for i, ln in enumerate(s.splitlines(), 1):
    if 'BuildTools' in ln or '19.51' in ln:
        print('  %d: %s' % (i, ln[:110]))

