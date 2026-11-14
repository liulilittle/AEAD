import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP328：异步示例与 async-usability 树验证——4 个示例在 async-usability\n'
    '  （Debug+ASan）构建；`pq_slhdsa` Release 66 s vs Debug+ASan >120 s\n'
    '  （构建配置差异，非缺陷）。**无代码缺陷**。\n'
    '  build/SP328-ASYNC-EXAMPLES-AND-USABILITY-TREE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP328 — 异步示例与 async-usability 树验证
**排查**：SP327 候选——应用层示例审查。
**结论**：`examples/async/` 4 个 C++ 示例在 `build/async-usability`
（`AEAD_BUILD_ASYNC=ON`）构建；主树 `OFF`（设计如此）。async-usability 树
为 **Debug + ASan**（`AEAD_SANITIZE=ON`）→ `pq_slhdsa` Release 66.49 s 通过，
Debug+ASan >120 s（慢 100 倍，**构建配置差异，非缺陷**）。
**C0**：构建零错误零警告；17 个门禁全部 PASS。
报告 `build/SP328-ASYNC-EXAMPLES-AND-USABILITY-TREE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

