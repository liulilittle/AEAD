import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP287：`check-doc-enum-comments.py` 同行多成员漏检——`MEMBER` 正则 '
    '`^...$`（`re.M`）要求整行匹配一个成员，真树 `aead_pq_slhdsa_alg` '
    '**12 个成员**写在 6 行（每行 2 个）→ **漏检**（`members: 302` 而非 '
    '`314`）。对 drift 判定无害（12 个成员均无注释），但计数失真。'
    '**修法**：新增 `split_members(line)`（按注释外逗号分割），注释 part '
    '回附前一成员（否则 55 个行尾注释误判 detached），纯注释 part 不重复计数。'
    '真树 `members: 314`、`drift: 0`。**变异 2/2 KILLED**。'
    'build/SP287-ENUM-COMMENTS-MULTI-MEMBER.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP287 — check-doc-enum-comments.py 同行多成员漏检
**排查**：`check-doc-api-comments.py` 的 `DECL` 不匹配注释内伪声明（0 个）；
`check-doc-enum-comments.py` 的 `MEMBER` 有**同型漏检**。
**漏检**：`MEMBER` 正则 `^...$`（`re.M`）要求整行匹配一个成员——真树
`aead_pq_slhdsa_alg` **12 个成员**写在 6 行（每行 2 个）→ **漏检**
（`members: 302` 而非 `314`）。对 drift 判定无害（12 个成员均无注释），
但计数失真。
**修法**：新增 `split_members(line)`（按注释外逗号分割），逐 part 匹配
`MEMBER`；注释 part 回附前一成员（否则 55 个行尾注释误判 detached）；
纯注释 part 不重复计数。真树 `members: 302 → 314`、`drift: 0`、PASS。
**两处自测缺陷（关键）**：① 初版注释 part 被当作独立 part → 55 个行尾
注释误判 detached（过度报告）；② 修正后注释 part 回附 → `members_total`
从 314 变 369（重复计数）→ 改为只设 `member_lines`，不计数。
**自测四项**：真树 PASS（`members: 314`）/ 同行两成员无注释计数 /
同行两成员带注释计数且无 drift / detached 注释 FAIL。
**变异 2/2 KILLED**：A（单成员 `finditer`）/ B（无注释回附）。
**C0**：无 C 代码改动；`check-doc-enum-comments.py` 真树 PASS；
17 个门禁全部 PASS。
报告 `build/SP287-ENUM-COMMENTS-MULTI-MEMBER.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

