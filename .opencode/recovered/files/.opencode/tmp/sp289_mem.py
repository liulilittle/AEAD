import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP289：`check-doc-enums.py` 的负值枚举崩溃缺陷——`resolve()` 的 '
    '`^(\\d+)$` **拒绝负值** → `aead_status`（19 个负值成员）返回 `None` '
    '→ 门禁存储 `hdr[\'aead_status\'] = None`；若文档内联 → `set(None)` '
    '抛 **TypeError 崩溃**。**当前无害**（无文档内联），但**结构性缺陷**。'
    '**修法**：`^(\\d+)$` → `^(-?\\d+)$`。真树 `resolve()` 返回 `None` 的枚举 '
    '**1 → 0**。**变异 1/1 KILLED**。'
    'build/SP289-DOC-ENUMS-NEGATIVE-VALUES.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP289 — check-doc-enums.py 的负值枚举崩溃缺陷
**排查**：`check-doc-typedefs.py` 无缺陷（17 个 typedef 全部真实）；
`check-doc-enums.py` 的 `ENUM` 截断 0 个、非数值成员值 0 个。
**缺陷**：`resolve()` 的 `^(\\d+)$` **拒绝负值** → `aead_status`（19 个
负值成员）返回 `None` → 门禁存储 `hdr['aead_status'] = None`；若文档内联
`aead_status` → `set(got) != set(want)` 中 `set(None)` 抛 **TypeError 崩溃**。
**当前无害**（无文档内联），但**结构性缺陷**。
**修法**：`^(\\d+)$` → `^(-?\\d+)$`。真树效果：`resolve()` 返回 `None` 的
枚举从 **1 → 0**；门禁 PASS。
**自测三项**：真树 PASS / 头文件负值枚举可解析 / 文档负值不匹配 FAIL。
**变异 1/1 KILLED**：A（`^(\\d+)$`）。
**C0**：无 C 代码改动；`check-doc-enums.py` 真树 PASS；17 个门禁全部 PASS。
报告 `build/SP289-DOC-ENUMS-NEGATIVE-VALUES.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

