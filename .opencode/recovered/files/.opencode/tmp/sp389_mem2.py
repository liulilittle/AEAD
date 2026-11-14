import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-716 aead_partial_overlap 边界正确性审查
[排查] SP388 同族候选——区间重叠判定。
[结论] 无缺陷——NULL/零长→0；`a==b`→0（合法原地）；`a<b`→`(b-a)<len`；
      `a>b`→`(a-b)<len2`；64 组合穷举 0 不一致；6 处调用全传 len==len2。
[判据] 相邻区间（距离==len）不重叠；精确相等为合法原地。
[实测] 64 组合穷举 0 不一致。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_partial_overlap(p, len, q, len2)` returns 0 for NULL/zero-length "
      "and for exact equality (legal in-place), and uses `(q-p) < len` when "
      "`p < q` else `(p-q) < len2` — adjacent ranges (distance == len) do not "
      "overlap.** When checking partial overlap, treat exact equality as "
      "legal in-place and use a half-open interval model so touching ranges "
      "are not misreported as overlapping (SP389, D-716).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

