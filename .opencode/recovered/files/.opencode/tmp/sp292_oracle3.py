#!/usr/bin/env python3
# SP292: does oracle-diff.sh use a JOBS variable anywhere?
import io, re
p = '/mnt/f/AEAD/scripts/oracle-diff.sh'
txt = io.open(p, encoding='utf-8', errors='replace').read()
for i, line in enumerate(txt.splitlines()):
    if re.search(r'\bJOBS\b', line):
        print('%4d: %s' % (i + 1, line.strip()[:90]))
print('---')
# how does the script run comparisons?  sequential or parallel?
for i, line in enumerate(txt.splitlines()):
    if 'for ' in line or 'xargs' in line or 'parallel' in line or '&' in line:
        print('%4d: %s' % (i + 1, line.strip()[:90]))

