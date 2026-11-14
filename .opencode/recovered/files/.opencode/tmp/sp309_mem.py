import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP309：改进变异测试（ctest 层验证）——`aead_ct_is_zero_u32` 改坏\n'
    '  （保留 `v` 使用，避免编译门拦截）→ ctest 层 **KILLED**（rc=8）；\n'
    '  恢复后 124/124 全过。build/SP309-MUTATION-TEST-LAYER-VERIFICATION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP309 — 改进变异测试（ctest 层验证）
**背景**：SP308 的变异体被**编译门**拦截（`-Werror`，未使用 `v`），未验证
ctest 层的红。
**改进**：变异体改为 `(void)v; return 0u;`（保留 `v` 使用，可编译）。
**结果**：`aead_ct_is_zero_u32` 改坏 → `ctest -R "aead_gcm|aead_ccm|aead_ocb"`
**rc=8（KILLED at test layer）**；恢复后 124/124 全过。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP309-MUTATION-TEST-LAYER-VERIFICATION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

