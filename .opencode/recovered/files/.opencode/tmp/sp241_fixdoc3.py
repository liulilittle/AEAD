import io, os

ROOT = '/mnt/f/AEAD'
p = os.path.join(ROOT, 'docs', 'build', 'VERIFICATION_BUILD.md')
s = io.open(p, encoding='utf-8', newline='').read()
old = "Microsoft (R) C/C++ Optimizing Compiler Version 19.51.36257 for x64"
new = "Microsoft (R) C/C++ Optimizing Compiler Version 19.44.35229 for x64"
if old in s:
    s = s.replace(old, new)
    io.open(p, 'w', encoding='utf-8', newline='').write(s)
    print('compiler banner sample corrected')
else:
    print('PATTERN NOT FOUND')

