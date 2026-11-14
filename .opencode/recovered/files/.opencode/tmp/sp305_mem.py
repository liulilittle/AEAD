import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP305：`code_blocks()` 统一到共享 `blocks()`——`check-doc-signatures.py` '
    '的 `code_blocks()` 支持 `~~~` 围栏，`docgate_common.py` 的 `blocks()` '
    '不支持（同一概念两种实现，C4-C6）。**修法**：`blocks()` 升级为支持 '
    '```` ``` ````+`~~~`（generator），`check-doc-signatures.py` 改为导入。'
    '真树 0 个未闭合围栏。**变异 1/1 KILLED**。'
    'build/SP305-BLOCKS-UNIFY-FENCES.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP305 — code_blocks() 统一到共享 blocks()（支持 ~~~ 围栏）
**排查**：SP304 候选——`check-doc-signatures.py` 的 `code_blocks()` 与
`docgate_common.py` 的 `blocks()` 统一。
**结论**：`code_blocks()` 支持 `~~~`，`blocks()` 不支持——**同一概念的两种
实现**（C4-C6）。
**修法**：`docgate_common.py` 的 `blocks()` 升级为支持 ```` ``` ````+`~~~`
（采用 `code_blocks()` 的实现，返回 generator）；`check-doc-signatures.py`
改为 `from docgate_common import blocks as code_blocks`。
真树效果：`blocks()` 现支持 `~~~`；0 个未闭合围栏（真树无影响）。
**自测两项**：四个门禁真树 PASS / `blocks()` 支持 ```` ``` ```` 与 `~~~` +
`check-doc-signatures.py` 使用共享函数。
**变异 1/1 KILLED**：A（回退 `blocks()` 为旧 list-based ```` ``` ````-only）。
**C0**：无 C 代码改动；四个门禁真树 PASS；17 个门禁全部 PASS。
报告 `build/SP305-BLOCKS-UNIFY-FENCES.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

