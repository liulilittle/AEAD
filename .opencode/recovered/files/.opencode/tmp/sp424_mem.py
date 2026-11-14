import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP424：`aead_parse_backend` 名称解析——26 项名称表（13 规范名\n'
    '  + 13 别名）；13/13 后端全覆盖；`unknown` 非后端名。**无缺陷**。\n'
    '  build/SP424-PARSE-BACKEND-NAMES.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP424 — aead_parse_backend 名称解析审查
**排查**：SP423 候选——后端名称解析表。
**结论**：26 项名称表（13 规范名 + 13 别名）；13/13 后端全覆盖；
`unknown` 非后端名。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP424-PARSE-BACKEND-NAMES.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

