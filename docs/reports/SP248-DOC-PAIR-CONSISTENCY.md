# SP248 — en/zh 文档代码块一致性：两处真实漂移与回归门禁

## 背景

SP247 收尾候选：审计 `docs/api/*.en.md` 与 `*.zh.md` 命令块一致性。
本轮对 34 对 en/zh 文档做代码块逐块对比。

## 一、发现两处真实漂移

### 漂移 1：zh 文档类型名拼写错误

`docs/api/aead_chacha20.zh.md:107` 写
`aead_chacha20_consumed(const aeada_chacha20_ctx *ctx)` —— 多一个 `a`。
真实类型是 `aead_chacha20_ctx`（`include/aead/aead_chacha20.h:50`）。
en 文档同行为正确拼写。**已修正**。

### 漂移 2：en 文档的里程碑常量过期

`docs/api/aead_tls_handshake.en.md` 内联了 4 个里程碑
（`EARLY/HANDSHAKE/APPLICATION/COMPLETE`），而头文件
`include/aead/aead_tls_handshake.h:91-98` 现有 **7 个**（新增
`C_HS 0x10` / `S_HS 0x20` / `C_AP 0x40` / `S_AP 0x80`）。
zh 文档**刻意**不内联（写"状态取值见头文件"），因此 zh 不过期，**en 过期**。
**已补齐 4 个常量**，与头文件逐字节一致。

## 二、其余 11 处差异均为**合法的翻译差异**

逐块做"仅代码"对比（剥掉 C 注释与空行）后，剩余差异全部是：
注释翻译、中文标点、或整块刻意省略（如 zh 把状态枚举留给头文件）。
**这些不是缺陷**，门禁以白名单形式接受。

## 三、回归门禁

新增 `scripts/check-doc-pair-consistency.py`：
对每对 en/zh 文档，剥掉注释后逐块比较**代码**，白名单记录刻意差异
（当前仅 `aead_tls_handshake` 块 1）。

```
RESULT: PASS -- 34 en/zh pairs have identical code blocks
```

## 四、自测与变异

自测（`.opencode/tmp/sp248_selftest.py`）三个夹具：
真树 → rc=0；植入拼写漂移 → rc=1 且点名 `aead_demo`；仅注释差异 → rc=0。

| 变异 | 结果 |
|---|---|
| A：`code_only` 不剥注释（`b = block`） | **KILLED**：自测报 `real tree must pass`（rc=1） |
| B：忽略白名单 | **KILLED**：门禁 rc=1，报 1 处差异 |
| 还原后 | rc=0 |

**变异 A 的失败方向值得记录**：它让门禁对**所有**翻译对报错（4 处），
属于"假阳性"而非"检测到漂移"——但自测的 `real tree must pass` 断言
恰好能识别这种"门禁变得不可用"的退化，这是该断言存在的理由。

## 五、符号存在性抽查（未做成门禁）

另尝试"文档引用的符号是否存在于 `include/aead/`"的自动核对：
初版抽取器漏掉缩进 `#define` 与枚举成员，产生 678 个假阳性；
逐步修正后仍剩 20 个，逐一核查**全部为误报**——
环境变量（`AEAD_PQ_BACKEND` 由 `tests/pq/bench_pq_keccak.c:65` 的 `setenv` 读取）、
内部符号（`aead_ghash_soft` 在 `src/aead/aead_gcm.c:150`）、
结构体名（`aead_siv_key`）、头文件名（`aead_kdf` 指 `aead_kdf.h`）。
**结论**：该核对需要人工判别，不适合做自动门禁；本轮只保留代码块一致性门禁。

## 未验证

- 白名单仅含 `aead_tls_handshake` 块 1；若其他对的某块也是"刻意省略"，
  门禁会误报——判据：新增刻意省略时必须同步加白名单，并在注释里写明理由。
- 门禁只比较**代码**，不校验代码块与头文件的**语义一致性**
  （漂移 2 那类"en 内联过期"只能靠人工或另写头文件对照门禁发现）。
- `docs/*.md`（非 `docs/api/`）与 `README.*.md` 未纳入本门禁。
