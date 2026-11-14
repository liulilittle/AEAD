import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-601 MEMBER 正则漏检同行多成员（check-doc-enum-comments.py）
[症状] `MEMBER` 正则 `^...$`（`re.M`）要求整行匹配一个成员——真树
     `aead_pq_slhdsa_alg` 12 个成员写在 6 行（每行 2 个）→ **漏检**
     （`members: 302` 而非 `314`）。对 drift 判定无害（12 个成员均无注释），
     但计数失真。
[根因] 单成员模式无法匹配 "A, B" 同行多成员。
[判据] ① 按**注释外**逗号分割行，逐 part 匹配；
     ② 注释 part 回附前一成员（否则行尾注释误判 detached）；
     ③ 判据：`members` 计数须等于真实成员数。
[实测] 真树 `members: 302 → 314`、`drift: 0`。
[同族] D-599（逐行 `.match()` 漏检跨行 inline 声明）、D-597（DECL 的
     `\\s+` 漏检 `*` 紧邻函数名）。

## D-602 注释 part 回附导致重复计数（SP287 自测缺陷）
[症状] 修正 D-601 时，注释 part 回附前一成员并计数 → `members_total`
     从 314 变 369（重复计数）。
[根因] 成员 part 已含注释，注释 part 再计数一次。
[判据] ① 注释 part 只设 `member_lines`，**不计数**；
     ② 判据：`members` 计数须等于真实成员数（314）。
[实测] 改为不计数后 `members: 314`。
[同族] D-600（家族回退不跳过 inline 函数体）、D-598（`\\s*` 过度匹配）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A single-member `^...$` pattern misses every member after the first '
    'on a shared line.** The SLH-DSA enum writes two members per line, so '
    '12 of its members were invisible to the comment-placement gate '
    '(`members: 302` vs 314). Split the line at commas outside comments and '
    'match each part (SP287, D-601).\n'
    '- **When splitting a line into member parts, a trailing comment becomes '
    'its own part and must be re-attached to the preceding member -- but '
    'must not be counted again.** Dropping it as a non-member made 55 '
    'trailing comments report as detached; counting it made `members_total` '
    'double-count (314 -> 369). Set the member-line marker only (SP287, '
    'D-602).\n'
)
marker = '- **A per-line `.match()` loop cannot see a multi-line declaration.**'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

