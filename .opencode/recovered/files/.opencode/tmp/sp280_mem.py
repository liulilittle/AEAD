import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP280：`check-doc-macro-usage.py` 白名单空 reason 盲区——'
    '`WHITELIST` 只验证"存在且未使用"，**不验证 reason 非空** → 空 reason '
    '被静默接受（与 D-582 同族）。**修法**：新增 `if not reason or '
    'not reason.strip(): FAIL`。**一处自测缺陷（关键）**：初版夹具复制 '
    '`scripts/` → `all_text()` 扫到 `check-doc-macro-usage.py` → 9 个宏报'
    '"now USED"；改为**不复制 `scripts/`** 后正确。**变异 2/2 KILLED**。'
    'build/SP280-MACRO-USAGE-EMPTY-REASON.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP280 — check-doc-macro-usage.py 的白名单空 reason 盲区
**盲区**：`WHITELIST` 只验证"存在且未使用"，**不验证 reason 非空** →
空 reason 被静默接受（与 D-582 同族）。真树 10 个 reason 全非空
（`ast` 扫描确认），但门禁未验证。
**修法**：`WHITELIST` 验证循环新增 `if not reason or not reason.strip():
FAIL`。探针：真树 + 一个空 reason → `FAIL whitelist: AEAD_TLS_HRR_RANDOM_BYTES
has an empty reason`。
**自测三项**：真树 PASS / 空 reason FAIL / 非空 reason PASS。
**一处自测缺陷（关键）**：初版夹具复制 `scripts/` → `all_text()` 扫到
`check-doc-macro-usage.py`（含全部宏名）→ 9 个白名单宏报"now USED"；
改为**不复制 `scripts/`** 后正确（`FAIL -- 1 whitelist problem(s)`）。
**变异 2/2 KILLED**：A（空 reason 检查禁用）/ B（空字符串被接受）。
**C0**：无 C 代码改动；`check-doc-macro-usage.py` 真树 PASS；17 个门禁全部 PASS。
报告 `build/SP280-MACRO-USAGE-EMPTY-REASON.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

