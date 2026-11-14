import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP261：文档内联**函数签名**与头文件一致性——清点 529 个头文件声明名、'
    '424 个文档内联声明名，**420/420 匹配**（4 个"缺失"是 `docs/superpowers/specs/` '
    '的 C++ Asio 方法，非公共 API）。签名比对发现**真实漂移**：'
    '`aead_rsa_v15_encrypt_seed` **缺 `seed_len`**（6 vs 7 参数，调用方按文档写会'
    '参数错位）、`aead_ecc_point_compress/decompress` 各少一个参数、'
    '`aead_rsa_{priv,pub}_{to,from}_{der,pem}` 8 个缺 `format` 参数名、'
    '`aead_dsa_k_rfc6979` 缺 `k_cap`、`aead_tls_ext_builder_init` 返回类型错'
    '（`aead_status` vs `void`）。**五个探针缺陷**（参数名剥离过粗、'
    '数组衰减顺序错误、宏值未归一、`...` 缩写误报、zh 未检查）。'
    '新增门禁 `scripts/check-doc-signatures.py`（参数名剥离 + 数组衰减优先 + '
    '宏值归一 + `...` 跳过计数）：**0 漂移**。'
    '**变异 3/3 KILLED**（禁用数组衰减；忽略返回类型；不检查 zh）。'
    'build/SP261-DOC-SIGNATURES.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP261 — 文档内联函数签名与头文件一致性
**清点**：头文件声明名 529；文档代码块内联声明名 424；**420/420 匹配**，
4 个"缺失"是 `docs/superpowers/specs/` 的 C++ Asio 方法（非公共 API）。
`docs/api/` 34/34 个文件都内联了原型。
**真实漂移（26 处，en/zh 各一份）**：
① `aead_rsa_v15_encrypt_seed` **缺 `seed_len`**（文档 6 参数 vs 头文件 7）——
调用方按文档写会参数错位；
② `aead_ecc_point_compress`（4 vs 5 参数）、`aead_ecc_point_decompress`（4 vs 5）；
③ `aead_rsa_{priv,pub}_{to,from}_{der,pem}` 8 个缺 `format` 参数名；
④ `aead_dsa_k_rfc6979` 缺 `k_cap`；
⑤ `aead_tls_ext_builder_init` 返回类型错（`aead_status` vs `void`）。
**五个探针缺陷**：参数名剥离过粗（数组参数被当成一个 token）；
**数组衰减顺序错误**（先剥名再补 `*` → `const uint8_t sk_seed[16]` 变成
`const uint8_t`，丢 `*`）；宏值未归一；`...` 缩写误报；zh 未检查。
**修法**：`docs/api/` 6 个文件（en/zh 对称）——ecc 2 个、pubkey 11 个、
tls_ext 1 个。
**新门禁** `scripts/check-doc-signatures.py`：参数名剥离 + **数组衰减优先** +
宏值归一 + `...` 跳过计数 → **0 漂移**。
**自测**：真树 rc=0；数值/宏等价 + 参数名剥离 rc=0；参数个数错 rc=1 且点名；
返回类型错 rc=1；数组衰减 rc=0；`...` 跳过并计数；zh 漂移 rc=1 且点名。
**变异 3/3 KILLED**：A（禁用数组衰减）；B（忽略返回类型）；C（不检查 zh）。
报告 `build/SP261-DOC-SIGNATURES.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

