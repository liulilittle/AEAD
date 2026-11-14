import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP391：`aead_status_str` 未知值路径与 default——20 cases 与枚举\n'
    '  `OK=0`+`-1..-19` 一一对应；default→"unknown status"（never NULL）；\n'
    '  无重复。**无缺陷**。build/SP391-STATUS-STR-UNKNOWN-PATH.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP391 — aead_status_str 未知值路径与 default 分支审查
**排查**：SP390 同族候选——`aead_status_str` out-of-range。
**结论**：20 cases 与枚举 `OK=0`+`-1..-19` 一一对应；default→
"unknown status"（never NULL）；无重复。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP391-STATUS-STR-UNKNOWN-PATH.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

