import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP332：孤儿门禁扫描——25 个孤儿脚本中 **7 个独立门禁全部可执行且\n'
    '  PASS**（text-encoding/missing/floor-model/digest-ship/tls1011/\n'
    '  tls12-psk/isa-census）；但**未接入门禁集**（与 SP330 同型）。\n'
    '  **无代码缺陷**。build/SP332-ORPHAN-GATE-SWEEP.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP332 — 孤儿门禁扫描
**排查**：SP331 候选——扫描其他未接入门禁集的脚本。
**结论**：25 个孤儿脚本中 7 个独立门禁全部可执行且 PASS
（`check-text-encoding.py`、`check-missing.sh`、`check-floor-model.py`、
`digest-ship-check.sh`、`tls1011-interop.sh`、`tls12-psk-interop.sh`、
`isa-kernel-census.py`/`isa-dead-kernel.py`）；但**未接入门禁集**（与 SP330
的 `check_kat_coverage.sh` 同型）。**无代码缺陷**。
**C0**：构建零错误零警告；ctest rc=0。
报告 `build/SP332-ORPHAN-GATE-SWEEP.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

