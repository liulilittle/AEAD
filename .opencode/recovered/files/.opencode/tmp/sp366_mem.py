import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP366：`aead_backend_selftest` 覆盖与架构守卫审查——13/13 覆盖 + default；\n'
    '  架构守卫与表宏一致（x86 5/ARM 1/SP4 5）；`selftest_all` 12 项顺序正确；\n'
    '  `aead_init` CAS 单次初始化 + NOT_SUPPORTED 回退 SOFT。**无缺陷**。\n'
    '  build/SP366-BACKEND-SELFTEST-COVERAGE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP366 — aead_backend_selftest 覆盖与架构守卫审查
**排查**：SP365 同族——`aead_backend_selftest` switch 覆盖 + 架构守卫。
**结论**：13/13 覆盖 + default；架构守卫与表宏一致（x86 5/ARM 1/SP4 5）；
`selftest_all` 12 项顺序正确；`aead_init` CAS 单次初始化 + NOT_SUPPORTED
回退 SOFT；测试覆盖 `test_api_core.c:57-58`。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP366-BACKEND-SELFTEST-COVERAGE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

