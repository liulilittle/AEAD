import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-589 AEAD_ALIGN 字段被 FIELD 正则漏检（check-doc-field-comments.py）
[症状] `FIELD` 正则 `^[ \\t]*(?P<type>...)` 要求字段**直接以类型开头**，
     但真树有 **19 个字段**是 `AEAD_ALIGN(...) uint8_t opaque[...]` 形式
     → 注释检查与 `gaps` 报告**双双漏检**。
[根因] 正则未考虑对齐宏前缀。
[判据] ① `FIELD` 必须支持 `AEAD_ALIGN(...)` 前缀；
     ② 判据：真树 `fields` 计数必须包含全部 `AEAD_ALIGN` 字段（208 → 227）。
[实测] 修法后 `fields: 227`、`documented structs: 55`；旧正则 19 漏检 → 0。
[同族] D-581（DECL 过度触发）、D-583（MEMBERISH 正则漏短名）。

## D-590 自测断言被 tail -1 截断（SP282 自测缺陷）
[症状] 初版第 3 项断言 `1/1 commented; missing: opaque`，但 `echo "$out" | tail -1`
     只打印最后一行 → 断言失败。
[根因] 断言用 `tail -1` 截断了多行输出。
[判据] ① 断言必须用 `grep` 匹配**完整输出**，不能只取最后一行；
     ② 判据：断言失败时必须打印相关行（`grep -E 'aead_x|documented'`）。
[实测] 改为 `grep 'missing: opaque'` 后自测 PASS。
[同族] D-584（文件名当内容 sed）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A field regex that requires the type at column 0 misses every '
    'aligned field.** `check-doc-field-comments.py` did not recognise '
    '`AEAD_ALIGN(...) uint8_t opaque[...]`, so 19 aligned fields escaped both '
    'the detached-comment check and the un-commented-field report. Allow an '
    'optional `AEAD_ALIGN(...)` prefix (SP282, D-589).\n'
    '- **Assert against the full gate output with `grep`, never `tail -1`.** '
    'A selftest that echoed only the last line could not match a multi-line '
    'report, so the assertion failed on a correct gate. Print the relevant '
    'lines when an assertion fails (SP282, D-590).\n'
)
marker = '- **A DEFERRED whitelist entry for a pair that is already identical'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

