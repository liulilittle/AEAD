import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP324：套件状态分类 vs 阻止排查——`aead_tls_suite_status` 是纯报告\n'
    '  函数（无调用者据此阻止）；套件选择由应用层负责，库提供记录层能力。\n'
    '  **无缺陷**（设计如此）。build/SP324-SUITE-STATUS-VS-ENFORCEMENT.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP324 — 套件状态分类 vs 阻止排查（无缺陷，设计如此）
**排查**：SP323 候选——状态分类是否阻止套件被选用。
**结论**：`aead_tls_suite_status` 是**纯报告函数**（无调用者据此阻止）；
套件选择由应用层负责，库提供记录层**能力**（RC4/3DES 路径存在，供测试/
互操作），不提供**协商**。注释明确设计意图（`aead_tls.c:1222`）。**无缺陷**。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP324-SUITE-STATUS-VS-ENFORCEMENT.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

