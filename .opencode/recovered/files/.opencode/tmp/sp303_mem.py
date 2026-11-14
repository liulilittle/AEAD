import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP303：`documented_files()` 重复知识提取为共享模块——3 个脚本'
    '（args/commands/values）**逐字相同**（hash `cdf122e2`），新增扫描根需改 '
    '3 处，漏改即产生 SP298 同族盲区。**修法**：新增 `scripts/docgate_common.py`，'
    '三个门禁改为 `from docgate_common import documented_files`。'
    '**变异 1/1 KILLED**。build/SP303-DOCGATE-COMMON-EXTRACTION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP303 — documented_files() 重复知识提取为共享模块
**排查**：SP302 候选——门禁脚本间的重复函数（C4-C6）。
**结论**：全量扫描 `scripts/*.py`——`documented_files()` 在 **3 个脚本**中
**逐字相同**（hash `cdf122e2`）；`strip_comments()` 4 变体（2 个语义不同）；
`documented_invocations()` 2 变体（语义不同）；`all_text()` 2 变体（语义不同）。
**缺陷**：`documented_files()` 重复知识——新增扫描根需改 3 处，漏改即产生
SP298 同族盲区（`check-doc-values.py` 正是因本地副本漏改而漏扫 `docs/build/`）。
**修法**：新增 `scripts/docgate_common.py`（唯一 `documented_files()`），
三个门禁改为 `from docgate_common import documented_files`。单一事实源。
**自测三项**：三个门禁真树 PASS / 三个门禁**使用同一函数对象**（身份检查）/
变异共享函数（移除 `docs/build/`）后文件数下降（91 → 7）。
**变异 1/1 KILLED**：A（`check-doc-args.py` 改回本地副本）。
**C0**：无 C 代码改动；三个门禁真树 PASS；17 个门禁全部 PASS。
报告 `build/SP303-DOCGATE-COMMON-EXTRACTION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

