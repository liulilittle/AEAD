# SP259 — 内联宏值门禁 + 未使用公共宏报告

## 背景

SP258 收尾候选：审计 `docs/api` 内联代码块与头文件的**语义一致性**（漂移 2 那类）。
SP248 靠人工发现漂移 2（en 内联 4 个里程碑，头文件有 7 个），本轮自动化。

## 一、两个门禁 + 一个报告

| 工具 | 作用 | 结果 |
|---|---|---|
| `check-doc-macro-values.py` | 文档内联的 `#define` 值必须与头文件一致 | **PASS：142 个全部一致** |
| `check-doc-macro-usage.py` | 报告"定义了但无处使用"的公共宏 | **10 个**（报告，非失败） |

### 内联值门禁

```
RESULT: PASS -- all 142 inlined macro(s) match the header
```

SP248 的漂移 2 修复**经受住了时间检验**——142 个内联宏全部与头文件一致。

### 未使用宏报告

```
AEAD_AES_BCAST_BYTES               aead_common.h          960u
AEAD_ARIA_KEY_PAD_BYTES            aead_aria.h            8u
AEAD_ARIA_MAX_KEY_SIZE             aead_aria.h            AEAD_ARIA_KEY_SIZE_256
AEAD_HKDF_MAX_OUT_BYTES            aead_kdf.h             (255u * 64u)
AEAD_HMAC_CTX_ALIGN                aead_kdf.h             64u
AEAD_POLY1305_KEY_BYTES            aead_common.h          32u
AEAD_POLY1305_TAG_BYTES            aead_common.h          16u
AEAD_TLS13_SCHEDULE_ALIGN          aead_kdf.h             64u
AEAD_TLS_HRR_RANDOM_BYTES          aead_tls_ext.h         32u
AEAD_TLS_HS_MSG_HELLO_REQUEST      aead_tls_handshake.h   0u
```

这 10 个宏在 `src/`、`tests/`、`bench/`、`docs/`、`scripts/` 中**完全没有使用者**。
**报告而非失败**：未使用的公共宏可能是**有意的 API 面**（调用方明天可能用），
仅凭"没人用"就删是错的。报告的价值是**让下一次碰 API 的人看见死重**。

## 二、三处探针缺陷（都是过度报告）

1. **`AEAD_` 前缀匹配全部 364 个宏**：分组用"最长 `_` 前缀"，`AEAD_` 命中所有宏，
   "内联 2 个、缺 362 个"被误报为漂移。**修正**：只处理 3..12 个成员的小组，
   且要求**内联了严格多数**（`have*2 > total`）。
2. **头文件卫哨被当作"缺失成员"**：`AEAD_DIGEST_H` 等是 `#ifndef` 卫哨，
   文档从不内联它们。**修正**：排除 `_H` 结尾与 `_INCLUDED`。
3. **跨头文件分组**：`AEAD_STREAM_` 同时匹配 `aead.h` 的 `AEAD_STREAM_CTX_*`
   与 `aead_aead.h` 的 `AEAD_STREAM_ALIGN`——**不同概念、不同头文件**。
   **修正**：分组**限定在单一头文件内**。

修正后从 8 处误报降到 **0 处真实漂移**——三个"候选"（`AEAD_ED448_MAGIC`、
`AEAD_HKDF_MAX_OUT_BYTES`、`AEAD_STREAM_ALIGN`）经查都是**未使用宏**或
**不同概念**，不是文档漂移。

## 三、自测与变异

自测夹具（`.opencode/tmp/sp259_selftest.py`）：值一致 → rc=0；
值不同 → rc=1 且点名宏；头文件未定义的宏 → 跳过；**注释差异 → 忽略**。

| 变异 | 首轮 | 修正后 |
|---|---|---|
| A：禁用值比较 | **KILLED** | KILLED |
| B：禁用注释剥离 | **SURVIVED** | **KILLED** |

**变异 B 首轮存活**：夹具把注释放在**头文件**里，而 `header_defines()`
在解析头文件时**已剥离整文件注释**，所以 `clean()` 的注释剥离是冗余的。
修正：把注释放到**文档**侧（`clean()` 实际处理的输入），变异立即暴露。
**教训**：与 SP251/SP252/SP255 同族——**变异存活时先确认被测路径真的被覆盖**。

## 四、C0

本轮无 C 代码改动（仅新增两个 Python 工具），编译门不适用；
四个文档门禁全部 rc=0。

## 未验证

- 门禁只比 **值**，不比**存在性**（头文件新增宏而文档没内联，属"未使用宏报告"的范畴）。
- "未使用"的判定基于**静态文本搜索**，若宏通过 X-macro 或宏拼接间接使用会误报
  （当前 10 个已逐一人工确认无间接使用）。
- 文档中的**行内代码**（single-backtick）未纳入；只查 fenced code block。
