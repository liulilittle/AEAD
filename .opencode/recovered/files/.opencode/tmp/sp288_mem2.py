import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-603 AEAD_ALIGN 前缀的 \s* 跨行致行号错误（check-doc-field-comments.py）
[症状] `FIELD` 的 `(?:AEAD_ALIGN\\([^)]*\\)\\s*)?` 中 `\\s*` 含 `\\n`，使
     match **起始于 `AEAD_ALIGN` 行**而非字段行 → `field_comment_lines`
     记录错误行号。当前无害（5 个字段无注释），未来加注释会误报 detached。
[根因] `\\s` 在 Python 正则中含 `\\n`；前缀组跨越了 `AEAD_ALIGN(...)` 行
     与字段行之间的换行。
[判据] ① `AEAD_ALIGN` 前缀的空白匹配必须用 `[ \\t]*`（不跨行）；
     ② 判据：`FIELD` match 的起始行必须包含字段名。
[实测] 修正后 5 个字段的 match 起始于字段行；`fields: 227`、`detached: 0`。
[同族] D-601（MEMBER 正则漏检同行多成员）、D-599（逐行 `.match()` 漏检跨行）。

## D-604 探针用未更新的独立正则致误判（SP288 排查陷阱）
[症状] 排查 SP287 时，探针 `sp287_missing.py` 用**独立 `MEMBER`**（未随
     门禁更新）→ 报告 12 个成员"仍漏检"，实为探针陈旧。
[根因] 探针复制门禁正则后未同步更新。
[判据] ① 探针必须**直接调用门禁模块**或**从门禁源码提取正则**；
     ② 判据：探针结论须与门禁实跑一致。
[实测] 直接从门禁导入正则后 12 个成员全部匹配。
[同族] D-484（变异锚点陈旧）、D-474（ctest 名与测试名混淆）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A `\\s*` after a prefix group can cross the newline and shift the '
    'match start line.** In `check-doc-field-comments.py` the optional '
    '`AEAD_ALIGN(...)` prefix used `\\s*`, so a match started at the '
    '`AEAD_ALIGN` line instead of the field line; the recorded comment-line '
    'set was wrong (latent -- no AEAD_ALIGN field has a comment today, but '
    'adding one would report it detached). Use `[ \\t]*` for prefix separators '
    '(SP288, D-603).\n'
    '- **A probe that copies a gate regex goes stale silently.** Checking the '
    'SP287 multi-member fix with an independent copy of the old `MEMBER` '
    'pattern reported 12 members still missing; importing the regex from the '
    'gate module showed 0. Derive probe patterns from the gate source, never '
    'from memory (SP288, D-604).\n'
)
marker = '- **A single-member `^...$` pattern misses every member after the first'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

