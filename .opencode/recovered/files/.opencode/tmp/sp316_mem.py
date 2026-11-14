import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP316：TLS/AEAD tag 比较路径排查——`aead_tag_equal` 被 9 个 AEAD 模式\n'
    '  共用（非 TLS 专用），极性契约由 SP315 验证（KILLED）。**无缺陷**。\n'
    '  build/SP316-TAG-COMPARISON-PATHS-NO-DEFECT.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP316 — TLS/AEAD tag 比较路径排查（无缺陷）
**排查**：SP315 候选——TLS 路径 tag 比较验证。
**结论**：`aead_tag_equal` 被 **9 个 AEAD 模式**共用（aegis/ascon/ccm/ccp/
eax/gcm/gcm_siv/ocb/siv），非 TLS 专用。SP315 的极性反转变异已被 AEAD
open() 测试拦截（rc=8）。**无缺陷**。
**C0**：构建零错误零警告；124/124 ctest 全过；17 个门禁全部 PASS。
报告 `build/SP316-TAG-COMPARISON-PATHS-NO-DEFECT.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

