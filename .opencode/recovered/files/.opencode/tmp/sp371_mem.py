import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP371：env 强制语义审查（apply_env/env_status/FORCE_BAD）——\n'
    '  apply_env 五类结果一致；FORCE_BAD(0x7F)→forced_get 映射 AUTO；\n'
    '  env_status 先 init 后返回；resolve env 检查优先于 requested 分支；\n'
    '  env 失败时 forced/env_status 一致。**无缺陷**。\n'
    '  build/SP371-ENV-FORCE-SEMANTICS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP371 — env 强制语义审查（apply_env / env_status / FORCE_BAD）
**排查**：SP370 同族——env 解析结果与 resolve 拒绝路径一致性。
**结论**：apply_env 五类结果一致；FORCE_BAD(0x7F)→forced_get 映射 AUTO；
env_status 先 init 后返回；resolve env 检查优先于 requested 分支；
env 失败时 forced/env_status 一致。**无缺陷**。
**C0**：纯审查未改码；ctest rc=0。
报告 `build/SP371-ENV-FORCE-SEMANTICS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

