import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP264：文档内联**普通 typedef 别名**与头文件一致性——头文件 17 个、'
    '文档内联 17 个（全部 `ctx_owner<...>` 别名），**0 个名字缺失、'
    '0 处底层类型漂移**。新增门禁 `scripts/check-doc-typedefs.py`'
    '（名字存在性 + 底层类型一致 + en/zh 对称）：**PASS 17/17**。'
    '**一个探针缺陷**：初版 `if \'{\' in blk: continue` 跳过含结构体的块，'
    '而 `ctx_owner` 别名与结构体**同块** → **0 个 typedef 被识别**（假阴性）；'
    '改为逐条匹配后 17 个全识别。**变异 4/4 KILLED**（A 禁类型比对、'
    'B 禁名字存在、C 禁对称、D 禁空白归一化）。build/SP264-DOC-TYPEDEFS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP264 — 文档内联 typedef 别名与头文件一致性
**清点**：头文件普通 typedef 17 个；文档内联 17 个（全部 `ctx_owner<...>`），
**0 个名字缺失、0 处底层类型漂移**。
**一个探针缺陷**：初版 `if '{' in blk: continue` **跳过含结构体的块**，
而 `ctx_owner` 别名与结构体**同块** → **0 个 typedef 被识别**（假阴性）；
改为**逐条匹配**（正则不含 `{}`，天然排除结构体）后 17 个全识别。
**教训**：跳过必须基于**条目级**判断，不能基于**块级**（与 D-540 空集通过同族）。
**新门禁** `scripts/check-doc-typedefs.py`：名字存在性 + **底层类型一致**
（空白归一化）+ en/zh 对称 → `PASS -- 17 typedef declaration(s) match`。
**自测五用例**：匹配 / 类型错 type=2 / **多行 typedef** rc=0 / 名字不存在 missing=2 /
en/zh 不对称 asym=1。
**变异 4/4 KILLED**：A（禁类型比对）、B（禁名字存在）、C（禁对称）、
D（禁空白归一化）。
报告 `build/SP264-DOC-TYPEDEFS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

