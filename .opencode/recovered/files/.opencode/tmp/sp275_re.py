#!/usr/bin/env python3
# SP275: why does the while-form dispatcher not match?
import io, re
txt = io.open('/mnt/f/AEAD/scripts/build-wsl.sh', encoding='utf-8', errors='replace').read()
m = re.search(r'(?:while\s+\[\s+\$#\s+-gt\s+0\s+\]\s*;?\s*do\s+)?'
              r'case\s+"\$\{?1[^"]*\}"?\s+in(.*?)esac', txt, re.S)
print('match:', bool(m))
if m:
    print('body head:', repr(m.group(1)[:80]))
else:
    i = txt.find('while [ $# -gt 0 ]')
    print('while idx:', i)
    print(repr(txt[i:i+120]))

