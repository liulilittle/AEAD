import ast
import io

for p in ('scripts/assert-floor-headroom.py',
          'scripts/assert-floor-headroom-selftest.py'):
    ast.parse(io.open(p, encoding='utf-8').read())
print('syntax OK')

