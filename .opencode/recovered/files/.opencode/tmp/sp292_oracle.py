#!/usr/bin/env python3
# SP292: inspect oracle-diff.sh's Usage and dispatcher for --jobs.
import io, re
p = '/mnt/f/AEAD/scripts/oracle-diff.sh'
txt = io.open(p, encoding='utf-8', errors='replace').read()
lines = txt.splitlines()
for i, line in enumerate(lines):
    if 'Usage:' in line:
        for k in range(i, min(i + 8, len(lines))):
            print('%4d: %s' % (k + 1, lines[k]))
        break
print()
print('=== dispatcher ===')
m = re.search(r'(?:while\s+\[\s+\$#\s+-gt\s+0\s+\]\s*;?\s*do\s+)?'
              r'case\s+"\$\{?1(?::-[^"}]*)?\}?"\s+in(.*?)esac', txt, re.S)
if m:
    for line in m.group(1).split('\n'):
        if 'jobs' in line or 'case' in line or 'esac' in line:
            print('  ' + line.strip()[:80])

