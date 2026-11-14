import importlib.util
import io
import re

spec = importlib.util.spec_from_file_location('c', 'scripts/assert-floor-headroom.py')
m = importlib.util.module_from_spec(spec)
spec.loader.exec_module(m)

text = io.open('build/perf-floor-gate/REPORT.md', encoding='utf-8', errors='replace').read()
rows = {}
for line in text.splitlines():
    mm = re.match(r'^\|\s*`?([a-z0-9-]+)`?\s*\|\s*([0-9.]+)\s*\|\s*(.*?)\s*\|\s*(?:yes|no)\s*\|\s*$', line)
    if mm:
        rows[mm.group(1)] = mm.group(3)
for prim in ('sm4-ctr', 'blake2b', 'sha3-256', 'sha3-512', 'ghash'):
    src = rows.get(prim, '')
    print('%-10s len=%-5d design_point=%s  has_reproduce=%s'
          % (prim, len(src), m.is_design_point(src), 'REPRODUCE' in src.upper()))

