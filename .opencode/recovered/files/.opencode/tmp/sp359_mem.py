import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP359：`aead_key_sane` 与 key 访问器非法输入处理审查——三重检查；\n'
    '  访问器非法→NONE/AUTO/0；`aead_key_clear` NULL 安全；`soft_core` PASS。\n'
    '  **无缺陷**。build/SP359-KEY-SANE-AND-ACCESSORS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP359 — aead_key_sane 与 key 访问器非法输入处理审查
**排查**：SP358 同族——`aead_key_sane` 与 key 访问器。
**结论**：`aead_key_sane` 三重检查（NULL+hdr_sane+kind==KEY）；访问器非法输入
返回安全默认（`NONE`/`AUTO`/`0`）；`aead_key_clear` NULL 安全；测试覆盖
未初始化/初始化/变体回读；`soft_core` PASS。**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP359-KEY-SANE-AND-ACCESSORS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

