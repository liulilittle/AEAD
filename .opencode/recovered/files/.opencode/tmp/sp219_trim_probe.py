import io
import re

# W8: trim.  discover.md grew by three entries; compress the longest remaining
# narrative block that carries no unique judgement (D-404 is a merged block).
p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8').read()
start = s.index('## D-404')
end = s.index('## D-405')
block = s[start:end]
print('D-404 block lines:', block.count('\n'))
print(block[:600])

