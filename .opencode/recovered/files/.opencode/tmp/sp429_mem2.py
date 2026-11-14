import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-756 aead_neon_counted_ops 与 aead_neon_ops 槽位对应验证
[排查] SP427 未验证项——两 NEON 表的槽位一一对应。
[结论] 无缺陷——22 vs 22，0 NULL 模式不匹配（剥离注释后）。
[判据] 计数表须与原始表逐槽 NULL 模式一致。
[实测] 22 == 22；0 不匹配。
[注意] 含块注释的表直接提取会误计槽数，须先剥离注释。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_neon_counted_ops` has exactly 22 slots matching "
      "`aead_neon_ops` slot-for-slot in NULL pattern (0 mismatches after "
      "stripping comments).** When comparing a counted wrapper table "
      "against its base table, strip comments first — a block comment "
      "inside an initializer inflates the naive slot count (SP429, D-756).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

