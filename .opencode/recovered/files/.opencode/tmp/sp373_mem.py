import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP373：`aead_hdr_sane` 四重检查与 hdr 字段边界审查——\n'
    '  hdr 布局 16 字节 + 静态断言；五重检查（NULL/kind/magic/abi/state）\n'
    '  全部存在；字段容量足够；magic 基值 0x41454144；测试覆盖\n'
    '  `test_core_utils.c:402-487`。**无缺陷**。\n'
    '  build/SP373-HDR-SANE-FIELD-BOUNDS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP373 — aead_hdr_sane 四重检查与 hdr 字段边界审查
**排查**：SP372 同族——`aead_hdr_sane` 检查逻辑 + `aead_hdr` 布局。
**结论**：hdr 布局 16 字节 + 静态断言；五重检查（NULL/kind/magic/abi/state）
全部存在；字段容量足够；magic 基值 0x41454144；测试覆盖
`test_core_utils.c:402-487`。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP373-HDR-SANE-FIELD-BOUNDS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

