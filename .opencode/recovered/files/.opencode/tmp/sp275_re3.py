#!/usr/bin/env python3
# SP275: trace the dispatcher regex on build-wsl.sh.
import io, re
txt = io.open('/mnt/f/AEAD/scripts/build-wsl.sh', encoding='utf-8', errors='replace').read()
pat = (r'(?:while\s+\[\s+\$#\s+-gt\s+0\s+\]\s*;?\s*do\s+)?'
       r'case\s+"\$\{?1(?::-[^"]*)?\}"\s+in(.*?)esac')
m = re.search(pat, txt, re.S)
print('match:', bool(m))
if m:
    print('body head:', repr(m.group(1)[:80]))
else:
    # try each piece
    print('while+case:', bool(re.search(r'while\s+\[\s+\$#\s+-gt\s+0\s+\]\s*;?\s*do\s+case', txt)))
    print('case form:', bool(re.search(r'case\s+"\$\{?1(?::-[^"]*)?\}"\s+in', txt)))

