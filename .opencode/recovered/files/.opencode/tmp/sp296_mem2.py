import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-620 gaps 报告截断致缺失列表不完整（check-doc-field-comments.py）
[症状] `miss[:6]` 截断 → `aead_aead_params`（15 个字段全未注释）只显示
     前 6 个，其余 9 个不可见 → 读者看不到完整缺失列表。
[根因] 报告打印时人为截断到 6 个。
[判据] ① 报告须打印全部缺失字段；
     ② 判据：`aead_aead_params` 的 15 个缺失字段全部可见。
[实测] 改为 `miss` 后全部 15 个可见。
[同族] D-617（`.inc` 后缀无实际影响）、D-619（字符串内转义无影响）。

## D-621 DECL 与 DECL_STAR 重复匹配已排除（check-doc-signatures.py）
[症状] 理论上 `DECL` 与 `DECL_STAR` 可能同时匹配同一声明 → 头文件字典
     含两个签名 / 文档块检查两次。
[排查] 真树头文件与文档块中 **0 个**同时匹配 → **无实际影响**。
[判据] ① 判定重复匹配是否致害，须统计同时匹配的声明数；
     ② 判据：0 个同时匹配。
[实测] 0 个 → 不修。
[同族] D-620（报告截断）、D-619（字符串内转义无影响）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A truncated report is an incomplete report.** `miss[:6]` hid 9 of '
    '15 un-commented fields of `aead_aead_params`; a reader could not see '
    'the full gap. Print the whole list (SP296, D-620).\n'
    '- **Before "fixing" a double-match risk, count the actual overlaps.** '
    '`DECL` and `DECL_STAR` in `check-doc-signatures.py` matched 0 '
    'declarations in common in both headers and docs, so the double-match '
    'concern was theoretical only (SP296, D-621).\n'
)
marker = '- **A per-line member splitter with no cross-line comment state'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

