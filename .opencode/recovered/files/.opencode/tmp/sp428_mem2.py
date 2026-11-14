import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-755 aead_soft_ops 槽位覆盖审查
[排查] SP427 未验证项——`AEAD_SOFT_OPS_INIT` 的槽位覆盖。
[结论] 无缺陷——22 字段 vs 22 槽完全对齐；11 非 NULL + 11 NULL
      （soft 不提供）；**修正 SP394 的 24 误记**。
[判据] ops 表初始化器槽位数须等于结构体字段数。
[实测] 22 == 22；两变体均对齐。
[纠正] SP394 记 "24 字段" 有误，实际 22。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_backend_ops` has 22 fields (not 24 — SP394 misrecorded) "
      "and `AEAD_SOFT_OPS_INIT` lists exactly 22 slots (11 non-NULL + 11 "
      "NULL).** When auditing an ops-table initializer, count the struct "
      "fields directly and compare against the initializer slot count — a "
      "positional initializer with a mismatched count is a silent "
      "corruption of every later slot (SP428, D-755).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

