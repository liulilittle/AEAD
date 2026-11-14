import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP427：`AEAD_*_TABLE` 宏条件编译——SP4 各架构 `#if`/`#else NULL`；\n'
    '  NEON 3 分支（counted/uncounted/NULL）。**无缺陷**。\n'
    '  build/SP427-ARCH-TABLE-MACROS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP427 — AEAD_*_TABLE 宏的条件编译行为审查
**排查**：SP426 未验证项——各架构表宏在非对应架构下的值。
**结论**：SP4 各架构 `#if`/`#else NULL`；NEON 3 分支（counted/uncounted/NULL）。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP427-ARCH-TABLE-MACROS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

