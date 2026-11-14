import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-587 DEFERRED 白名单未验证（check-doc-enums.py）
[症状] `DEFERRED` 对**已一致**的枚举 → 静默接受（未验证，同 D-582）。
     探针：DEFERRED 条目 + en/zh 完全一致 → 旧行为 PASS。
[根因] `DEFERRED` 只被"读取"（`drop()`），从未被"验证"。
[判据] ① `se == sz` 且 `deferred_here` 非空 → **FAIL**；
     ② 判据：已一致的 DEFERRED 夹具必须 FAIL。
[实测] 修法后已一致夹具 → rc=1 FAIL；真树仍 PASS。
[同族] D-582（whitelist 未验证）、D-585（空 reason）。

## D-588 无 DEFERRED 时不对称检查被跳过（结构性缺陷）
[症状] 原代码 `if se != sz:` 内定义 `drop()`，但 `drop()` 实际定义在
     `if deferred_here:` 内 → **无 DEFERRED 时整个不对称检查被跳过**。
     自测第 5 项（无 DEFERRED 真实不对称）**PASS**——暴露真实门禁缺陷。
[根因] 重构时把 `drop()` 定义放进 `if deferred_here:` 块，连带跳过了
     `se != sz` 检查。
[判据] ① `drop()` 必须**无条件定义**；② `se == sz` / `se != sz` 两分支独立；
     ③ 判据：无 DEFERRED 的真实不对称必须 FAIL。
[实测] 修法后自测第 5 项 → rc=1 FAIL；变异 B（恢复跳过）被 KILLED。
[同族] D-581（DECL 过度触发）、D-566（自测只打印不判退出码）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A DEFERRED whitelist entry for a pair that is already identical is '
    'stale or silently expanded: FAIL it.** `check-doc-enums.py` dropped '
    'deferred enums before comparing but never checked that the pair actually '
    'differed, so an entry for an identical pair passed. Require `se != sz` '
    'when `DEFERRED` is non-empty (SP281, D-587).\n'
    '- **A helper defined inside an `if` block silently skips the enclosing '
    'check when the condition is false.** `check-doc-enums.py` defined '
    '`drop()` inside `if deferred_here:`, so with no DEFERRED entries the '
    '`se != sz` asymmetry check never ran — a real asymmetry passed. Define '
    'helpers unconditionally and keep the branches independent '
    '(SP281, D-588).\n'
)
marker = '- **A whitelist entry without a reason is a silent exemption'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

