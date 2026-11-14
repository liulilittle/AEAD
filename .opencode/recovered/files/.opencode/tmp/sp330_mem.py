import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP330：KAT 覆盖门禁与 AEAD 测试覆盖审查——8 个 AEAD 模式测试覆盖\n'
    '  完整（null/invalid/tamper/tag/boundary）；`check_kat_coverage.sh` rc=1\n'
    '  为**误报**（camellia KAT 由 `test_camellia.c` 独立遍历），且该脚本为\n'
    '  **孤儿门禁**（未接入门禁集）。**无代码缺陷**。\n'
    '  build/SP330-KAT-COVERAGE-AND-AEAD-TESTS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP330 — KAT 覆盖门禁与 AEAD 测试覆盖审查
**排查**：SP329 候选——AEAD 完整性维护（KAT/边界/错误路径覆盖）。
**结论**：8 个 AEAD 模式测试覆盖完整；`check_kat_coverage.sh` rc=1 为
**误报**（`kat_camellia.h` 由 `test_camellia.c:57-62` 独立遍历，非
`verify_kats` 目标），且该脚本为**孤儿门禁**（未接入 `scripts/` 或
`build-all.sh`）。**无代码缺陷**。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP330-KAT-COVERAGE-AND-AEAD-TESTS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

