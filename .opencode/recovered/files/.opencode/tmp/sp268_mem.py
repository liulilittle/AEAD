import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP268：枚举成员注释**位置**一致性——27 个枚举、302 个成员；'
    '**独立注释行 10 个 = 7 个分组标题 + 3 个多行注释起始行，0 个真正漂移**。'
    '**一个被证伪的方向**（与 SP267 同型）："独立注释提到成员式标识符"→ '
    '2 处候选全是误报（`SHA2`/`SHAKE` 是家族名，非成员名）；'
    '收紧为 `AEAD_[A-Z0-9_]{2,}` 后 0 漂移。'
    '新增门禁 `scripts/check-doc-enum-comments.py`（成员注释必须在**成员行**；'
    '不命名 `AEAD_*` 的独立注释=合法分组标题；多行起始行不计；'
    '命名成员的独立注释=漂移 FAIL）：**PASS**。'
    '**变异 3/3 KILLED**（A 禁漂移检测、B 正则丢尾注释、C 移除多行检查）。'
    'build/SP268-ENUM-COMMENT-PLACEMENT.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP268 — 枚举成员注释的位置一致性
**清点**：27 个枚举、302 个成员；**独立注释行 10 个 = 7 个分组标题
（合法）+ 3 个多行注释起始行（合法），0 个真正漂移**。
**一个被证伪的方向**（与 SP267 同型）："独立注释提到成员式标识符"→
2 处候选（`/* SHA2 family */`、`/* SHAKE family */`）**全是误报**
（`SHA2`/`SHAKE` 是家族名，非成员名）；收紧为 `AEAD_[A-Z0-9_]{2,}`
（枚举自身命名方案）后 **0 漂移**。
**新门禁** `scripts/check-doc-enum-comments.py`：① **不变量**——成员注释
必须是**成员行尾注释**；② **允许的例外**——不命名 `AEAD_*` 的独立注释
为**分组标题**（合法，报告计数）；③ **多行注释起始行**不计；
④ **漂移**——命名 `AEAD_*` 成员的独立注释 → FAIL。
→ `PASS -- every enum member comment sits on its member's line`。
**自测四用例**：尾注释 PASS（members=2）/ **分组标题允许**（headers=1）/
**独立注释命名成员 FAIL 且点名** / **多行起始行不计**。
**变异 3/3 KILLED**：A（禁漂移检测）、B（正则丢尾注释）、
C（移除多行起始行检查）。
报告 `build/SP268-ENUM-COMMENT-PLACEMENT.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

