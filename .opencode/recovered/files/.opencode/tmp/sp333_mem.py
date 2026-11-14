import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP333：独立门禁变异敏感性验证——`check-text-encoding.py`/\n'
    '  `check-floor-model.py`/`digest-ship-check.sh` **3/3 KILLED**（rc=1→0）；\n'
    '  `check-missing.sh`/`isa-census` 非门禁（审计/报告）。**无代码缺陷**。\n'
    '  build/SP333-INDEPENDENT-GATE-MUTATION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP333 — 独立门禁变异敏感性验证
**排查**：SP332 候选——验证 7 个独立门禁是否真能检测回归。
**结论**：3/3 可变异门禁全部 KILLED（`check-text-encoding.py` 注入 U+FFFD、
`check-floor-model.py` 改 model floor、`digest-ship-check.sh` 改函数名）；
`check-missing.sh`/`isa-kernel-census.py` 非门禁（审计/报告）；TLS interop
未变异（依赖外部 OpenSSL）。**无代码缺陷**。
**C0**：构建零错误零警告；ctest rc=0（变异恢复后）。
报告 `build/SP333-INDEPENDENT-GATE-MUTATION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

