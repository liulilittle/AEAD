import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP285：`check-doc-signatures.py` 的 `DECL` 漏检 `*` 紧邻函数名——'
    '`ret` 组与 `name` 组间是 `\\s+`（要求空格），但 '
    '`AEAD_API const char *aead_foo(...)` 中 `*` 与 `aead_foo` 间**无空格** '
    '→ **20 个声明漏检**（`aead_extra_name`/`aead_status_str` 等）。'
    '**修法**：新增 `DECL_STAR`（`ret` 以 `*` 结尾 + ` *` 分隔）与 `DECL` 并用。'
    '**一处自测缺陷**：初版用 `\\s*`（`DECL` 直接改）→ **过度匹配**'
    '（`ret` 吞掉 `aead_gcm`，文档散文 `seal`/`open` 误报为幽灵函数）；'
    '改用 `DECL_STAR` 后正确。**变异 2/2 KILLED**。'
    'build/SP285-SIGNATURES-STAR-RETURN-MISSED.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP285 — check-doc-signatures.py 的 DECL 漏检 * 紧邻函数名
**排查**：`DECL` 用 `re.S` + `finditer(t)`——**已跨行**，无 SP284 同型续行断链。
**漏检**：`DECL` 的 `ret` 组与 `name` 组间是 `\\s+`（**要求空格**），而
`AEAD_API const char *aead_foo(...)` 中 `*` 与 `aead_foo` 间**无空格**
→ **20 个声明漏检**（`aead_extra_name`、`aead_status_str`、`aead_cipher_name`、
`aead_backend_name`、`aead_tls_suite_at` 等）。
**修法**：新增 `DECL_STAR`（`ret` 组以 `*` 结尾 + ` *` 分隔），与 `DECL` 并用
（头文件字典 + 文档块双重扫描）。真树 `semantic signature mismatches: 0`。
**自测四项**：真树 PASS / `*` 紧邻名匹配 / 错误返回类型 FAIL / 正确签名 PASS。
**一处自测缺陷**：初版用 `\\s*`（`DECL` 直接改）→ **过度匹配**（`ret` 组
吞掉 `aead_gcm`，文档散文 `seal`/`open` 被误报为幽灵函数）。改用
`DECL_STAR`（`ret` 必须以 `*` 结尾）后正确。
**变异 2/2 KILLED**：A（`DECL_STAR` 删除）/ B（`DECL_STAR` 不用于头文件字典）。
**C0**：无 C 代码改动；`check-doc-signatures.py` 真树 PASS；17 个门禁全部 PASS。
报告 `build/SP285-SIGNATURES-STAR-RETURN-MISSED.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

