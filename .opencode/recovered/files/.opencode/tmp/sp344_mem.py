import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP344：`aead_ct_is_zero_u32` 域外行为与注释一致性——`(v-1)>>31` 对\n'
    '  `v ≥ 2^31` 错误返回 1，但 3 处调用全部传字节 OR（域 0..0xFF，不可达）；\n'
    '  注释声明域限制。**已修复**。build/SP344-CT-IS-ZERO-DOMAIN-AND-COMMENT.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP344 — aead_ct_is_zero_u32 域外行为与注释一致性
**排查**：SP343 候选——审查 `aead_ct_is_zero_u32` 的实现与注释。
**发现**：`(v-1)>>31` 对 `v ≥ 2^31` 错误返回 1；但 3 处调用全部传字节 OR
（域 `0..0xFF`，不可达）；注释未声明域限制。
**修复**：`src/core/aead_internal.h:338-346` 注释声明域限制。
**验证**：构建零错误零警告；21/21 门禁 PASS。**已修复**。
报告 `build/SP344-CT-IS-ZERO-DOMAIN-AND-COMMENT.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

