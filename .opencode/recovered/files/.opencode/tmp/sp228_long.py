import io
import re

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8').read()
parts = re.split(r'(?m)^## ', s)
rows = [(part.count('\n'), part.split('\n', 1)[0][:70]) for part in parts]
rows.sort(reverse=True)
for n, name in rows[:4]:
    print('%4d  %s' % (n, name))

