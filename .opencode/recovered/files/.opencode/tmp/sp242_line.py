import io
s = io.open('build/sp242-dispatch.log', encoding='utf-8', errors='replace').read()
for l in s.splitlines():
    if 'dispatch:' in l and ' -> ' in l:
        print(repr(l))
        break

