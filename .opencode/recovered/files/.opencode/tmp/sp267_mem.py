import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP267：结构体字段注释**位置**一致性——57 个结构体、**208 个字段**'
    '（修正探针后；初版只识别 177），带注释 22 个，**游离注释行 0 个**。'
    '**一个探针缺陷**：FIELD 正则要求 `type\\s+ptr`，而 `const char *name` '
    '的 type 是**两个词** → 所有 `const char *` 字段被漏（少 31 个），'
    '且 5 个正常尾注释被误报为"游离"；修正后 0 游离。'
    '新增门禁 `scripts/check-doc-field-comments.py`（字段注释必须是**字段行尾注释**，'
    '游离即 FAIL；已文档化结构的未注释字段列为报告）：**PASS**。'
    '**一个被证伪的方向**：注释提到"别的字段概念"→ 3 处候选全是误报'
    '（注释描述取值含义），改用**位置不变量**。'
    '**变异 3/3 KILLED**（A 禁游离检测、B 正则丢 const 前缀、C 禁缺口报告）。'
    'build/SP267-FIELD-COMMENT-PLACEMENT.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP267 — 结构体字段注释的位置一致性
**清点**：57 个结构体、**208 个字段**（修正探针后；初版只识别 177），
带注释 22 个，**游离注释行 0 个**。
**一个探针缺陷**：FIELD 正则要求 `type\\s+ptr`，而 `const char     *name;`
的 type 是**两个词**（`const char`）、`*` 前有空格 → **所有 `const char *`
字段被漏**（字段数少 31），且 5 个**正常**尾注释被误报为"游离"。
修正：type 允许 `(?:const\\s+)?` 前缀 → **0 游离**。
**新门禁** `scripts/check-doc-field-comments.py`：① **不变量**——字段注释
必须是**字段所在行的尾注释**，结构体内不在字段行上的注释即**游离** → FAIL；
② **报告**——`docs/api` 中出现的结构体的未注释字段列为文档覆盖线索
（不 FAIL，多为自解释的不透明布局）。
**一个被证伪的方向**：初版"注释提到别的字段概念"→ 3 处候选
（`aead_tls_suite_info` 的 `block_len`/`fixed_iv_len`/`explicit_len`）
逐一核对后**全是误报**（注释描述取值含义，如 "1 for stream/AEAD"）→
放弃该方向，改用**位置不变量**（可验证、零误报）。
**自测五用例**：尾注释 PASS / **游离注释 FAIL 且点名** /
**`const char *` 字段正确解析**（fields=2）/ 数组字段 PASS /
已文档化结构的缺口被报告。
**变异 3/3 KILLED**：A（禁游离检测）、B（正则丢 `const` 前缀）、
C（禁缺口报告）。
报告 `build/SP267-FIELD-COMMENT-PLACEMENT.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

