# SP261 — 文档内联函数签名与头文件一致性

## 背景

SP260 收尾候选：审计文档内联的**函数签名**（此前只查 `#define` 值）。

## 一、清点

- 头文件声明名：**529**；文档代码块内联声明名：**424**。
- 逐名比对（`sp261_inv2.py`）：**420/420 匹配**，4 个"缺失"是
  `docs/superpowers/specs/` 里的 C++ Asio 方法（`async_handshake` 等），
  **不是公共 API**，不适用。
- `docs/api/` **34/34 个文件**都内联了原型。

## 二、签名比对：发现真实漂移

**探针缺陷先行**（`sp261_sig.py`→`sig5.py` 五轮）：
1. 参数名剥离过粗（`aead_ecc_curve c` → `aead_ecc_curve`，但数组参数
   `uint8_t pub[32]` 被当成一个 token）；
2. **顺序错误**：先剥名再补 `*`，导致 `const uint8_t sk_seed[16]` →
   `const uint8_t`（丢了 `*`）；
3. 修正为**数组衰减优先**（`name[size]` 整体换成 `*`）后归零。

**真实漂移（74 处报告 → 26 处真实，en/zh 各一份）**：

| 函数 | 文档 | 头文件 |
|---|---|---|
| `aead_ecc_point_compress` | 4 参数，`out`/`out_len` | 5 参数，`compressed`/`compressed_cap`/`compressed_len` |
| `aead_ecc_point_decompress` | 4 参数，`in`/`in_len` | 5 参数，`compressed`/`compressed_len`/`pub`/`pub_cap` |
| `aead_rsa_v15_encrypt_seed` | **缺 `seed_len`**（6 参数） | 7 参数 |
| `aead_rsa_{priv,pub}_{to,from}_{der,pem}`（8 个） | `aead_rsa_format`（无参数名） | `aead_rsa_format format` |
| `aead_dsa_k_rfc6979` | 5 参数，`k`/`k_len` | 6 参数，`k`/`k_cap`/`k_len` |
| `aead_tls_ext_builder_init` | 返回 `aead_status` | 返回 `void` |

**最严重的是 `aead_rsa_v15_encrypt_seed` 缺 `seed_len`**：调用方按文档写
会少传一个参数，编译期就报错（或更糟：参数错位）。

## 三、修复

`docs/api/` 6 个文件（en/zh 对称）：
- `aead_ecc.en.md` / `aead_ecc.zh.md`：point_compress/decompress 参数对齐；
- `aead_pubkey.en.md` / `aead_pubkey.zh.md`：RSA 8 函数补 `format` 参数名、
  `encrypt_seed` 补 `seed_len`、`dsa_k_rfc6979` 补 `k_cap`；
- `aead_tls_ext.en.md` / `aead_tls_ext.zh.md`：`builder_init` 返回 `void`。

## 四、新门禁

`scripts/check-doc-signatures.py`：
- 解析头文件与文档代码块的**函数声明**；
- **参数名剥离**（`NAME_TAIL`/`NAME_TAIL_MID`）；
- **数组衰减**（`name[size]` → `*`，优先于剥名）；
- **宏值归一**（`AEAD_ED25519_SIG_BYTES` → `64`，与文档数字等价）；
- `...` 缩写原型**跳过并计数**（不误报）。

结果：**`=== semantic signature mismatches: 0 ===`**。

## 五、自测与变异

自测（`.opencode/tmp/sp261_selftest.py`）：真树 rc=0；数值/宏等价 + 参数名剥离
rc=0；**参数个数错** rc=1 且点名；**返回类型错** rc=1；数组衰减 rc=0；
`...` 跳过并计数；**zh 漂移** rc=1 且点名。

| 变异 | 结果 |
|---|---|
| A：禁用数组衰减 | **KILLED**（数组参数不再等价） |
| B：忽略返回类型 | **KILLED** |
| C：不检查 zh | **KILLED** |
| 还原后 | selftest rc=0 |

## 六、C0

本轮**无 C 代码改动**（只改文档 + 新增 Python 门禁），编译门不适用。
七个文档门禁全部 rc=0。

## 未验证

- 文档内联的**宏值**一致性由 SP259 门禁覆盖（142 个），本轮不重复；
- `...` 缩写原型（6 个）未做逐参数核对，只确认其存在；
- 参数名剥离对 `const uint8_t *const x` 之类双重限定符未专门测试。
