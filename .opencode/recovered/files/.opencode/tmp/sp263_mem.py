import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP263：文档内联**枚举定义**与头文件一致性——头文件 27 个、文档内联 3 个，'
    '**0 个名字缺失、0 处成员漂移**（初版 2 处"不匹配"都在 `docs/superpowers/specs/` '
    '设计文档，非 API）。新增门禁 `scripts/check-doc-enums.py`：名字存在性 + '
    '**成员名集合一致（顺序不敏感）** + **显式/隐式值等价解析** + en/zh 对称'
    '（`DEFERRED` 豁免 zh 刻意省略的 `aead_tls_hs_state`，与 SP248 白名单同源）：'
    '**PASS 3/3**。**变异 5/5 KILLED**（A 禁成员名、B 禁成员值、C 禁名字存在、'
    'D 禁对称、E 禁隐式值解析）。**一处变异陷阱**：变异 C 让门禁 KeyError 崩溃，'
    '加 `assert_reported` 守卫后以"门禁崩溃而非报告"断言 KILLED（D-542 同族）。'
    'build/SP263-DOC-ENUMS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP263 — 文档内联枚举定义与头文件一致性
**清点**：头文件 `typedef enum` 27 个；文档内联 3 个（`aead_rsa_format`、
`aead_tls_hs_event`、`aead_tls_hs_state`），**0 个名字缺失**。
初版 2 处"不匹配"都在 `docs/superpowers/specs/` 设计文档（非 API）。
**成员比对**：3 个枚举与头文件**成员名、显式值全部一致**。
**en/zh 一处刻意不对称**：`aead_tls_handshake.zh.md` 故意省略
`aead_tls_hs_state`（"状态取值见头文件"），与 SP248 白名单同源 →
本门禁 `DEFERRED` 表豁免。
**新门禁** `scripts/check-doc-enums.py`：名字存在性 + **成员名集合一致**
（**顺序不敏感**——枚举成员是集合）+ **显式/隐式值等价解析**
（`AEAD_DEMO_A` 隐式为 0 == 头文件 `= 0`）+ en/zh 对称 → `PASS 3/3`。
**自测八用例**：匹配 / 换序 PASS / 隐式值 PASS / 缺成员 name=2 / 多成员 name=2 /
值错 value=2 且点名 / 名字不存在 missing=2 / en/zh 不对称 asym=1。
**变异 5/5 KILLED**：A（禁成员名）、B（禁成员值）、C（禁名字存在）、
D（禁对称）、E（禁隐式值解析）。
**变异陷阱**：C 让门禁 KeyError 崩溃 → 加 `assert_reported` 守卫，
以"门禁崩溃而非报告"断言 KILLED（D-542 同族）。
报告 `build/SP263-DOC-ENUMS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

