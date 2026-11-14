import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP346：`aead_internal.h` helper 域/溢出行为审查——`aead_bswap64`（无条件）\n'
    '  /load/store（条件 swap）/`inc_be32/64`（溢出检查）/`stream_ctr_inc`\n'
    '  （128 位进位）全部正确。**无缺陷**。\n'
    '  build/SP346-INTERNAL-HELPERS-DOMAIN-REVIEW.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP346 — aead_internal.h helper 域/溢出行为审查
**排查**：SP344 同族延伸——审查 `aead_internal.h` 其他 helper。
**结论**：`aead_bswap64`（无条件反转）/`aead_load/store`（条件 swap）/
`aead_inc_be32/64`（溢出检查）/`stream_ctr_inc`（128 位进位逻辑）全部正确。
**无缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP346-INTERNAL-HELPERS-DOMAIN-REVIEW.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

