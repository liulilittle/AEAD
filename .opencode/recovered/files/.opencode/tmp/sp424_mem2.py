import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-751 aead_parse_backend 名称解析审查
[排查] SP423 候选——后端名称解析表。
[结论] 无缺陷——26 项名称表（13 规范名 + 13 别名）；13/13 后端全覆盖；
      `unknown` 非后端名。
[判据] 每后端须至少一个规范名；default 字符串不得作为后端名接受。
[实测] 13/13 覆盖；`unknown` 不在表中。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
# SP424 adds no new principle (parse_backend covered by SP362).
print('memory.md unchanged (no new principle; parse_backend covered by SP362)')

