import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP422：`aead_backend_selftest`/`selftest_all` KAT 覆盖与守卫——\n'
    '  selftest 架构守卫 + default；selftest_all 遍历 12 后端全覆盖。\n'
    '  **无缺陷**。build/SP422-BACKEND-SELFTEST-COVERAGE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP422 — aead_backend_selftest / selftest_all KAT 覆盖与架构守卫审查
**排查**：SP421 候选——后端自测的覆盖与守卫。
**结论**：selftest 架构守卫 + default；selftest_all 遍历 12 后端全覆盖。
**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP422-BACKEND-SELFTEST-COVERAGE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

