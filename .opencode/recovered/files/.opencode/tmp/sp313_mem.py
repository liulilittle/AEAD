import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP313：真非等价变异验证——`& 1u` → `& 2u`（在 `v=0` 即相等缓冲区时\n'
    '  非等价）→ ctest 层 **KILLED**（rc=8）。验证测试套件对非等价变异的\n'
    '  敏感性。build/SP313-NON-EQUIVALENT-MUTATION-VERIFICATION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP313 — 真非等价变异验证（& 1u → & 2u）
**背景**：SP310/SP311/SP312 连续修正 `>> 30` 的等价性定性。本轮寻找
**真非等价**变异验证测试敏感性。
**分析**：`f(v) = ((v-1)>>31) & 1`，调用方 `1u - f(v)`。对 `v=0`（`diff=0`，
相等缓冲区）：`f=1` → `1-f=0`（相等）。变异 `& 2u` 给出 `f=0` → `1-0=1`
（**误判为不等**）→ **可观测的非等价变异**。
**结果**：`& 2u` 变异 → ctest 层 **KILLED**（rc=8）；恢复后全过。
**结论**：测试套件对**非等价**变异敏感（SP310 的 `>> 30` 是等价变异，
不存活才是异常）。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP313-NON-EQUIVALENT-MUTATION-VERIFICATION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

