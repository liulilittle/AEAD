import io
import re

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8').read()
parts = re.split(r'(?m)^## ', s)
rows = []
for k, part in enumerate(parts):
    name = part.split('\n', 1)[0][:70]
    rows.append((part.count('\n'), name, k))
rows.sort(reverse=True)
for n, name, k in rows[:8]:
    print('%4d  %s' % (n, name))

