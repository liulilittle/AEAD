import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-670 命令替换 $(... | ...) 的 PIPESTATUS 语义审查
[排查] SP342 未验证项——命令替换内管道的 `PIPESTATUS` 子 shell 语义。
[结论] 无缺陷——58 处赋值含管道；10 处测试值全部正确（`grep -c` 无匹配→
      `"0"`；`grep -oE`/`find`/`comm` 无匹配→空；`${var:-0}` 默认值兜底）。
[判据] 命令替换内管道的退出状态被丢弃；测试值须匹配管道无匹配时的输出。
[实测] 探针验证多匹配/无匹配行为正确。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **58 `VAR=$(... | ...)` assignments exist; the 10 that test the value '
    'are all correct because they match the pipeline\'s no-match output '
    '(`grep -c` -> "0", `grep -oE`/`find`/`comm` -> empty, `${var:-0}` '
    'default).** A command substitution\'s exit status is discarded by the '
    'assignment, so only the VALUE can be tested; verify the no-match value '
    'with a probe before trusting a `-z`/`-gt` check (SP343, D-670).\n'
)
marker = '- **All three pipeline-then-status sites use `PIPESTATUS[0]` correctly '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

