import io
p = 'build/perf-floor-gate/ctest-digest_dispatch.log'
s = io.open(p, encoding='utf-8', errors='replace').read()
i = s.find('dispatch: SHA-512')
print('context around first occurrence:')
print(repr(s[max(0, i-120):i+60]))
print()
# How many physical lines contain 'dispatch:'?
lines = [n for n, l in enumerate(s.splitlines(), 1) if 'dispatch:' in l]
print('physical lines containing "dispatch:":', len(lines), lines[:5])

