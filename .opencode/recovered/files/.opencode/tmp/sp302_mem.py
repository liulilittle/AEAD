import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP302：`check-doc-orphans.py` 的白名单改为单一事实源——`KNOWN` 硬编码 '
    '10 个宏名，与 `check-doc-macro-usage.py` 的 `WHITELIST`（带理由字典）'
    '**重复知识**（C4-C6）。**修法**：从 `check-doc-macro-usage.py` 导入 '
    '`WHITELIST`，`KNOWN = set(WHITELIST)`。真树仍 PASS。**变异 1/1 KILLED**。'
    'build/SP302-ORPHANS-SINGLE-SOURCE-WHITELIST.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP302 — check-doc-orphans.py 的白名单改为单一事实源
**排查**：SP301 候选——`check-doc-orphans.py` 的 `KNOWN` 与
`check-doc-macro-usage.py` 的 `WHITELIST` 一致性。
**结论**：成员完全一致（10 个），但 `KNOWN` 是**裸集合**、`WHITELIST` 是
**带理由字典**，两处独立维护 → **重复知识**（C4-C6），且 `KNOWN` 无理由字段。
**修法**：`check-doc-orphans.py` 改为从 `check-doc-macro-usage.py` 导入
`WHITELIST`（`KNOWN = set(WHITELIST)`）。`check-doc-macro-usage.py` 有
`__main__` 门，导入不触发其报告。单一事实源，理由只在一处维护。
**自测两项**：真树 PASS / `KNOWN` 跟随导入的 `WHITELIST`（新增白名单条目 →
该宏不再被报告为孤儿）。
**变异 1/1 KILLED**：A（硬编码 `KNOWN`）。
**C0**：无 C 代码改动；`check-doc-orphans.py` 真树 PASS；17 个门禁全部 PASS。
报告 `build/SP302-ORPHANS-SINGLE-SOURCE-WHITELIST.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

