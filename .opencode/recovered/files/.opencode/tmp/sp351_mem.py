import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP351：反汇编验证 `aead_secure_zero` 的 volatile 写——`-O3` 下\n'
    '  **16 处 `movb` + 3 处 `movaps`**（pxor 零），写全部保留（未消除）。\n'
    '  **无缺陷**。build/SP351-SECURE-ZERO-DISASM.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP351 — 反汇编验证 aead_secure_zero 的 volatile 写
**排查**：SP350 未验证项——反汇编验证 `volatile` 写未被 `-O3` 消除。
**结论**：`-O3` 下 16 处 `movb $0x0` + 3 处 `movaps`（pxor 零）+ 9 处 `pxor`
全部保留；字节粒度精确（偏移 0x0..0xd 逐字节）。**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP351-SECURE-ZERO-DISASM.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

