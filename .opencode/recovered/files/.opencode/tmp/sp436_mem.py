import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP436：`aead_backend_resolve` env 交互——NULL/init/poison/env/\n'
    '  forced/best 全路径 + announce；parse 表 26 行覆盖 13 后端；\n'
    '  别名全部一致。**无缺陷**。build/SP436-BACKEND-RESOLVE-ENV.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP436 — aead_backend_resolve env 交互完整性审查
**排查**：SP435 候选——后端解析与 env 交互。
**结论**：NULL/init/poison/env/forced/best 全路径 + announce；
parse 表 26 行覆盖 13 后端（0 缺失 0 多余）；别名全部一致。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP436-BACKEND-RESOLVE-ENV.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-763 aead_backend_resolve env 交互完整性审查
[排查] SP435 候选——后端解析与 env 交互。
[结论] 无缺陷——NULL/init/poison/env/forced/best 全路径 + announce；
      parse 表 26 行覆盖 13 后端（0 缺失 0 多余）；别名全部一致。
[判据] 解析表须覆盖全部后端；别名须与 name 一致；失败路径须显式。
[实测] 26 行 == 13 后端全覆盖；26 别名全部 OK。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

