import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP446：`aead_init` CAS 状态机（4 态）+ `aead_selftest_all` 12 后端\n'
    '  遍历；集合与 pick_best 对齐（0 缺失 0 多余）。**无缺陷**。\n'
    '  build/SP446-INIT-SELFTEST-ALL.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP446 — aead_init CAS 状态机与 aead_selftest_all 调度审查
**排查**：SP445 候选——init/selftest 域。
**结论**：CAS 4 态（UNINIT/BUSY/OK/FAIL）；selftest_all 12 后端遍历；
集合与 pick_best 对齐（0 缺失 0 多余）。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP446-INIT-SELFTEST-ALL.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

p3 = '.opencode/discover.md'
s3 = io.open(p3, encoding='utf-8', newline='').read()
block3 = '''
## D-773 aead_init CAS 状态机与 aead_selftest_all 调度审查
[排查] SP445 候选——init/selftest 域。
[结论] 无缺陷——CAS 4 态；selftest_all 12 后端遍历；集合与 pick_best 对齐。
[判据] 状态机须覆盖全部转移；selftest 表须与 pick_best 集合一致。
[实测] UNINIT/BUSY/OK/FAIL 4 态；12 == 12（0 缺失 0 多余）。
'''
if not s3.endswith('\n'):
    s3 += '\n'
s3 += block3
io.open(p3, 'w', encoding='utf-8', newline='').write(s3)
print('discover.md updated')

