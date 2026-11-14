import io
import re

s = io.open('.opencode/discover.md', encoding='utf-8').read()
parts = re.split(r'(?m)^## ', s)
rows = [(p.count('\n'), p.split('\n', 1)[0][:70]) for p in parts]
rows.sort(reverse=True)
for n, name in rows[:3]:
    print('%4d  %s' % (n, name))

