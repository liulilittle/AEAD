import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP343：命令替换 `$(... | ...)` 的 `PIPESTATUS` 语义审查——58 处赋值\n'
    '  含管道，10 处测试值**全部正确**（`grep -c` 无匹配→`"0"`；`grep -oE`/\n'
    '  `find`/`comm` 无匹配→空）。**无缺陷**。\n'
    '  build/SP343-COMMAND-SUBSTITUTION-PIPESTATUS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP343 — 命令替换 $(... | ...) 的 PIPESTATUS 语义审查
**排查**：SP342 未验证项——命令替换内管道的 `PIPESTATUS` 子 shell 语义。
**结论**：58 处 `VAR=$(... | ...)` 赋值；10 处测试值**全部正确**
（`grep -c` 无匹配→`"0"`；`grep -oE`/`find`/`comm` 无匹配→空；`${var:-0}`
默认值兜底）。探针验证多匹配/无匹配行为正确。**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP343-COMMAND-SUBSTITUTION-PIPESTATUS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

