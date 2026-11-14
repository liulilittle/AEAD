import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP362：backend 名称往返一致性审查（name ↔ parse）——\n'
    '  13/13 往返 0 失败；26 条目（13 规范名 + 13 别名）；大小写不敏感；\n'
    '  NULL/未知拒绝；测试覆盖往返 + 大小写 + 拒绝。**无缺陷**。\n'
    '  build/SP362-BACKEND-NAME-ROUNDTRIP.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP362 — backend 名称往返一致性审查（name ↔ parse）
**排查**：SP361 同族——`aead_backend_name` 与 `aead_backend_from_name` 互逆映射。
**结论**：13/13 往返 0 失败；parse 表 26 条目（13 规范名 + 13 别名）；
大小写不敏感（`aead_name_eq`）；NULL/未知拒绝；测试覆盖往返 + 大小写 + 拒绝。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP362-BACKEND-NAME-ROUNDTRIP.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

