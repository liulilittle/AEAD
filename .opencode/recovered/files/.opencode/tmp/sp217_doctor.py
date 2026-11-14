import io
import re

src = 'build/perf-floor-gate/REPORT.md'
dst = '.opencode/tmp/sp217-warn.md'
text = io.open(src, encoding='utf-8', errors='replace').read()

# A status word the consumer's allowlist does not know about ("WARN(...)")
# simulates any future/renamed status: the row must not silently disappear.
row = re.search(r'^\|\s*`?sm4-ctr`?\s*\|.*\|\s*PASS\s*\|.*$', text, re.M)
if not row:
    print('sm4-ctr PASS row not found')
    raise SystemExit(1)
new_line = row.group(0).replace('| PASS |', '| WARN(changed-status) |', 1)
io.open(dst, 'w', encoding='utf-8', newline='\n').write(
    text.replace(row.group(0), new_line, 1))
print('wrote', dst)
print('row now:', new_line[:120])

