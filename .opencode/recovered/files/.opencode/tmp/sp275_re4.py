#!/usr/bin/env python3
# SP275: trace the case pattern.
import io, re
txt = io.open('/mnt/f/AEAD/scripts/build-wsl.sh', encoding='utf-8', errors='replace').read()
i = txt.find('case "$1" in')
print('case idx:', i)
print('literal:', repr(txt[i:i+20]))
# The pattern expects `"$1"` or `"${1...}"` -- test
for pat in [r'case\s+"\$1"\s+in', r'case\s+"\$\{1[^}]*\}"\s+in', r'case\s+"\$\{?1(?::-[^"]*)?\}"\s+in']:
    print(repr(pat), '->', bool(re.search(pat, txt)))

