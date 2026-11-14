import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP345：`aead_ct_eq_u8` 死代码发现——`src/`/`tests/`/`bench/`/`include/`\n'
    '  全无引用（非公开 API）；`aead_bswap64` 非死代码（同文件 4 处调用）。\n'
    '  **须用户决策**（删除需许可）。build/SP345-CT-EQ-U8-DEAD-CODE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP345 — aead_ct_eq_u8 死代码发现
**排查**：SP344 未验证项——验证 `aead_ct_eq_u8` 的调用方域。
**结论**：`aead_ct_eq_u8` **无调用方**（`src/`/`tests/`/`bench/`/`include/`
全无引用，非公开 API）；`aead_bswap64` 非死代码（同文件 4 处调用，扫描器
误判已修正）。**须用户决策**（删除需许可）。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP345-CT-EQ-U8-DEAD-CODE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

