#!/usr/bin/env python3
# SP275: test the regex against the exact text.
import io, re
txt = io.open('/mnt/f/AEAD/scripts/build-wsl.sh', encoding='utf-8', errors='replace').read()
i = txt.find('while [ $# -gt 0 ]')
seg = txt[i:i+120]
print('segment:', repr(seg))
pat = r'(?:while\s+\[\s+\$#\s+-gt\s+0\s+\]\s*;?\s*do\s+)?case\s+"\$\{?1[^"]*\}"?\s+in(.*?)esac'
m = re.search(pat, seg, re.S)
print('match on segment:', bool(m))
# Try simpler
m2 = re.search(r'case\s+"\$1"\s+in(.*?)esac', txt, re.S)
print('plain case match:', bool(m2))
if m2:
    print('body head:', repr(m2.group(1)[:60]))

