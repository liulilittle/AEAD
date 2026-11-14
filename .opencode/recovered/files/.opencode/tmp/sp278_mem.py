import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP278：`check-doc-signatures.py` 幽灵函数名盲区——文档内联头文件'
    '**不存在的函数名**（幽灵函数）→ `if n not in hdr: continue` **静默跳过**'
    '（与 D-571/D-573/D-577/D-578 同族）。**直接修产生 79 误报**——`DECL` '
    '正则匹配散文小写词（`modes`/`context`/`time`）。**修法**：① 新增 '
    '`code_blocks()` 只扫 fenced block；② 块内先 `strip_comments`'
    '（`DECL` 的 `ret` 组非贪婪，注释 `*/` 后声明会误匹配 `variant`）。'
    '真树 **0 误报**。**自测六项**：真树 PASS / 幽灵函数 FAIL / 错误签名 FAIL / '
    '正确签名 PASS / 注释后声明不误报 / 散文忽略。**变异 3/3 KILLED**。'
    'build/SP278-DOC-SIGNATURES-GHOST-FUNCTION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP278 — check-doc-signatures.py 的幽灵函数名盲区与注释误匹配
**盲区**：文档内联头文件**不存在的函数名**（幽灵函数）→ `if n not in hdr:
continue` **静默跳过**（与 D-571/D-573/D-577/D-578 同族）。
**直接修产生 79 误报**——`DECL` 正则匹配散文小写词（`modes`/`context`/`time`）。
**修法**：① 新增 `code_blocks()` 只扫 fenced block；② 块内先
`strip_comments`（`DECL` 的 `ret` 组非贪婪，注释 `*/` 后声明会误匹配
`variant`）。真树 **0 误报**（`semantic signature mismatches: 0`）。
**自测六项**：真树 PASS / 幽灵函数 FAIL / 错误签名 FAIL / 正确签名 PASS /
注释后声明不误报 / 散文忽略。
**变异 3/3 KILLED**：A（幽灵函数静默跳过）/ B（剥注释禁用）/
C（代码块限制移除）。
**C0**：无 C 代码改动；`check-doc-signatures.py` 真树 PASS；17 个门禁全部 PASS。
**已知限制**：`abbrev`（`...` 缩写）计数无上限——当前 6 个缩写是有意的
（`aead_gcm_stream_init_decrypt(...)` 表示"与同名 `_init` 相同"），门禁无法
验证等价性，收紧会误报真实文档。
报告 `build/SP278-DOC-SIGNATURES-GHOST-FUNCTION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

