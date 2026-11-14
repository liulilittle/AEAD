import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP262：文档内联**结构体定义**与头文件一致性——头文件 57 个、文档内联 18 个，'
    '**0 个名字缺失、0 处字段漂移、en/zh 18/18 对称**（初版 3 处"不匹配"全是'
    '文档注释，剥注释后归零）。新增门禁 `scripts/check-doc-structs.py`'
    '（名字存在性 + 字段列表一致 + en/zh 对称）：**PASS 18/18**。'
    '**一个门禁陷阱**：初版只扫 `docs/api/` 而 `aead_key` 在 `docs/PORTABILITY.md`，'
    '实跑报 "0 checked" 且 PASS（空集通过）——改 `os.walk(docs)` 递归修正。'
    '**自测缺陷修正（关键）**：初版 zh 总滞后 en，field/name/asym 三个检查'
    '**从不在同一用例独立触发**，变异 A/B/C 首轮全部 SURVIVED；改为'
    '**每用例断言精确失败计数**后 4/4 KILLED（另：变异 C 初轮以 IndexError '
    '崩溃冒充击杀，加"计数行必须存在"守卫修正）。build/SP262-DOC-STRUCTS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP262 — 文档内联结构体定义与头文件一致性
**清点**：头文件 `typedef struct` 57 个；文档代码块内联 18 个，
**0 个名字缺失**。覆盖 `aead_alg_info`、`aead_aead_params`、`aead_buf`、
`aead_cpu_info`、`aead_digest_ctx`、`aead_key`、`aead_tls_record_ctx` 等。
**字段比对**：初版 3 处"不匹配"**全是文档注释**（`aead_alg_info` 的
`block_len`/`tag_len`、`aead_x509_verify_options` 的 `now`），剥注释后 **0 处**；
en/zh **18/18 对称**。结论：**文档内联结构体与头文件一致，无需修改文档**。
**新门禁** `scripts/check-doc-structs.py`：名字存在性 + **字段列表一致**
（剥注释后逐字段）+ en/zh 对称 → `PASS -- 18 struct declaration(s) match`。
**门禁陷阱**：初版只扫 `docs/api/`，而 `aead_key` 在 **`docs/PORTABILITY.md`**，
实跑报 **"0 checked" 且 PASS**（空集通过）→ 改 `os.walk(docs)` 递归。
**自测缺陷修正（关键）**：初版 zh 总滞后 en，field/name/asym 三个检查
**从不在同一用例独立触发** → 变异 A/B/C 首轮全部 SURVIVED；改为
**每用例断言精确失败计数**（用例 2 field=2、用例 4 missing=2、用例 5 asym=1）后
**4/4 KILLED**（A 禁用字段比对、B 禁用对称、C 禁用名字存在、D 禁用注释剥离）。
**另一处**：变异 C 初轮以 IndexError 崩溃冒充击杀——加"计数行必须存在"守卫。
报告 `build/SP262-DOC-STRUCTS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

