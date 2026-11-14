import io
import re

src = 'build/perf-floor-gate/REPORT.md'
real = io.open(src, encoding='utf-8', errors='replace').read()

# baseline: one line per primitive, tab separated, with header comment lines
fp = re.search(r'^- kernel fingerprint: `([^`]*)`', real, re.M).group(1)
cpu = re.search(r'^- cpu: `([^`]*)`', real, re.M).group(1)
baseline = ['# cpu: ' + cpu, '# kernel fingerprint: ' + fp]
for m in re.finditer(r'^\|\s*`?([a-z0-9-]+)`?\s*\|\s*[a-z0-9()\-]+\s*\|\s*'
                     r'([0-9.]+)\s*\|', real, re.M):
    baseline.append('%s\t%s' % (m.group(1), m.group(2)))
io.open('.opencode/tmp/sp217-baseline.txt', 'w', encoding='utf-8',
        newline='\n').write('\n'.join(baseline) + '\n')
print('baseline lines:', len(baseline) - 2)

# report with one primitive's measurement replaced by "n/a" (what a SKIP row
# looks like), i.e. the row the relative check silently drops.
row = re.search(r'^\|\s*`?sm4-ctr`?\s*\|\s*[a-z0-9()\-]+\s*\|\s*([0-9.]+)\s*\|.*$',
                real, re.M)
if not row:
    print('sm4-ctr row not found')
    raise SystemExit(1)
doctored = real.replace(row.group(0), row.group(0).replace(
    '| %s |' % row.group(1), '| n/a |', 1), 1)
io.open('.opencode/tmp/sp217-rel-report.md', 'w', encoding='utf-8',
        newline='\n').write(doctored)
print('doctored row:', doctored.split('\n')[real.split('\n').index(row.group(0))])

