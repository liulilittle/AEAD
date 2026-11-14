import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP304：`blocks()` 重复知识提取为共享模块——3 个脚本'
    '（enums/structs/typedefs）**逐字相同**（hash `940902f1`），新增围栏类型'
    '需改 3 处，漏改即产生扫描盲区（C4-C6）。**修法**：`docgate_common.py` '
    '新增 `blocks()`，三个门禁改为导入。**变异 1/1 KILLED**。'
    'build/SP304-BLOCKS-COMMON-EXTRACTION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP304 — blocks() 重复知识提取为共享模块
**排查**：SP303 候选——`blocks`（3 个脚本）是否语义相同（重复知识）。
**结论**：`blocks()` 在 **3 个脚本**中**逐字相同**（hash `940902f1`）：
`check-doc-enums.py`、`check-doc-structs.py`、`check-doc-typedefs.py`。
**缺陷**：重复知识——新增围栏类型（如 `~~~`）或调整正则需改 3 处，
漏改即产生扫描盲区（违反 C4-C6）。
**修法**：`scripts/docgate_common.py` 新增 `blocks()`，三个门禁改为
`from docgate_common import blocks`。单一事实源。
**自测三项**：三个门禁真树 PASS / 三个门禁**使用同一函数对象**（身份检查）/
变异共享 `blocks()` 正则后提取数归零。
**变异 1/1 KILLED**：A（`check-doc-enums.py` 改回本地副本）。
**C0**：无 C 代码改动；三个门禁真树 PASS；17 个门禁全部 PASS。
报告 `build/SP304-BLOCKS-COMMON-EXTRACTION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

