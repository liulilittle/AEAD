import io, re
p = 'scripts/check-tree-coverage.sh'
s = io.open(p, encoding='utf-8', newline='').read()
old = 'for d in "${ROOT}"/build-*" "${ROOT}"/build/wsl-*; do'
new = 'for d in "${ROOT}"/build-*/ "${ROOT}"/build/wsl-*/; do'
if old in s:
    s = s.replace(old, new, 1)
    io.open(p, 'w', encoding='utf-8', newline='').write(s)
    print('glob fixed')
else:
    print('PATTERN NOT FOUND -- dumping bytes around the loop')
    i = s.find('for d in')
    print(repr(s[i:i+90]))

