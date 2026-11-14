import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP281：`check-doc-enums.py` DEFERRED 白名单盲区与不对称检查跳过——'
    '① `DEFERRED` 对已一致的枚举 → 静默接受（未验证）；'
    '② **结构性缺陷**：原代码 `if deferred_here:` 包裹整个不对称检查 → '
    '**无 DEFERRED 时完全不检查** `se != sz`。**修法**：`drop()` 无条件定义，'
    '`se == sz` / `se != sz` 两分支独立 + DEFERRED 验证。'
    '**一处自测缺陷（关键）**：初版第 5 项（无 DEFERRED 真实不对称）PASS——'
    '暴露了真实门禁缺陷。**变异 2/2 KILLED**。'
    'build/SP281-DOC-ENUMS-DEFERRED-VERIFICATION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP281 — check-doc-enums.py 的 DEFERRED 白名单盲区与不对称检查跳过
**盲区**：① `DEFERRED` 对**已一致**的枚举 → 静默接受（未验证，同 D-582）；
② **结构性缺陷**：原代码 `if se != sz:` 内定义 `drop()`，本轮重构时发现
`drop()` 定义在 `if deferred_here:` 内 → **无 DEFERRED 时整个不对称检查被跳过**。
**修法**：`drop()` 无条件定义，`se == sz`（DEFERRED 非空 → FAIL）/
`se != sz`（`drop(se) != drop(sz)` → FAIL）两分支独立。
**自测五项**：真树 PASS / DEFERRED 真实 PASS / DEFERRED 已一致 FAIL /
DEFERRED 未定义 FAIL / 无 DEFERRED 真实不对称 FAIL。
**一处自测缺陷（关键）**：初版第 5 项（无 DEFERRED 真实不对称）**PASS**——
因为原代码 `if deferred_here:` 包裹整个不对称检查，无 DEFERRED 时
**完全不检查**。这是**真实的门禁缺陷**，由自测第 5 项暴露。
**变异 2/2 KILLED**：A（DEFERRED 验证禁用）/ B（无 DEFERRED 时不对称检查跳过）。
**C0**：无 C 代码改动；`check-doc-enums.py` 真树 PASS；17 个门禁全部 PASS。
报告 `build/SP281-DOC-ENUMS-DEFERRED-VERIFICATION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

