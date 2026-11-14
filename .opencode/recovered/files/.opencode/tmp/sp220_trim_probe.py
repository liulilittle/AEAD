import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8').read()

start = s.index('## D-335')
end = s.index('## D-337')
print('D-335 block:')
print(s[start:end])

