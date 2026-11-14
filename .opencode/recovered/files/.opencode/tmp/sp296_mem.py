import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP296：`check-doc-field-comments.py` 的 `gaps` 报告截断——'
    '`miss[:6]` 截断 → `aead_aead_params`（15 个字段全未注释）只显示前 6 个，'
    '读者**看不到完整缺失列表**。**修法**：`miss[:6]` → `miss`（全部打印）。'
    '真树显示全部 15 个字段。**变异 1/1 KILLED**。'
    'build/SP296-FIELD-COMMENTS-GAPS-TRUNCATION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP296 — check-doc-field-comments.py 的 gaps 报告截断
**排查**：`check-doc-signatures.py` 的 `DECL`/`DECL_STAR` 0 个重复匹配
（无缺陷）；`check-doc-api-comments.py` 的 `#define` 紧邻声明处理正确
（无缺陷）；`check-doc-field-comments.py` 的 `gaps` 报告**截断** → **真实缺陷**。
**缺陷**：`miss[:6]` 截断 → `aead_aead_params`（15 个字段全未注释）只显示
前 6 个（`mode, key, siv_key, raw_key, nonce, nonce_len`），其余 9 个
（`ad, ad_count, in, in_len, out, out_cap, tag, tag_len, flags`）不可见。
**修法**：`miss[:6]` → `miss`（打印全部缺失字段）。真树显示全部 15 个字段。
**自测二项**：真树 PASS（完整列表）/ 8 个未注释字段全部显示。
**变异 1/1 KILLED**：A（截断到 6）。
**C0**：无 C 代码改动；`check-doc-field-comments.py` 真树 PASS；
17 个门禁全部 PASS。
报告 `build/SP296-FIELD-COMMENTS-GAPS-TRUNCATION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

