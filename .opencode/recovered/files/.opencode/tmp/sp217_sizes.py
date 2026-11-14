import io
import re

for path in ('.opencode/discover.md', '.opencode/process.md', '.opencode/memory.md'):
    lines = io.open(path, encoding='utf-8').read().split('\n')
    print(path, len(lines) - 1, 'lines')

text = io.open('.opencode/discover.md', encoding='utf-8').read()
blocks = []
pos = None
name = None
for m in re.finditer(r'^## (D-[\w]+|D-\d+[a-z]?).*$', text, re.M):
    if pos is not None:
        blocks.append((name, text.count('\n', pos, m.start())))
    pos = m.start()
    name = m.group(1)
if pos is not None:
    blocks.append((name, text.count('\n', pos, len(text))))
blocks.sort(key=lambda b: -b[1])
print('longest blocks:')
for n, c in blocks[:12]:
    print('  %-10s %d' % (n, c))

