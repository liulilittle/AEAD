import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP308：功能性验证——C 代码构建 + 124/124 ctest 全过 +\n'
    '  变异测试（`aead_ct_is_zero_u32` 改坏 → 编译门拦截，KILLED）。\n'
    '  前序排查已穷尽门禁脚本的重复知识与扫描范围问题，转向功能性验证。\n'
    '  **本轮无缺陷**。build/SP308-FUNCTIONAL-VERIFICATION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP308 — 功能性验证（C 代码构建 + ctest + 变异测试）
**背景**：SP306/SP307 连续 2 轮排查无缺陷，门禁脚本的重复知识与扫描范围
问题已穷尽，转向功能性验证。
**验证**：`cmake --build build/wsl-release-native` rc=0；
`ctest --test-dir build/wsl-release-native` **124/124 全过**（rc=0）。
**变异测试**：改坏 `aead_ct_is_zero_u32`（`src/core/aead_internal.h`）→
编译门拦截（`-Werror`，未使用 `v`）→ **KILLED**；恢复后 124/124 全过。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP308-FUNCTIONAL-VERIFICATION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

