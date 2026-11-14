# 契约不一致记录 / Contract inconsistencies

本文件记录实现模式层时发现的、**公共头文件与可实现语义之间**的不一致。
按任务纪律：**不修改 `include/aead/*.h`**，在此记录，实现选择可证明正确的一侧，
并由测试锁定行为。

This file records every place where the frozen public headers cannot be
satisfied literally, what the implementation does instead, and which test pins
the behaviour. The headers are never edited.

---

## 优先级分类 / Priority classification

| # | 项目 | 级别 | 详见 | 一句话 |
|---|---|---|---|---|
| 1 | `AEAD_STREAM_CTX_BYTES` 448 vs 注释 1472 | **DOC-ONLY** | §1 | 注释过时；宏才是 ABI，实现按宏，offsetof 断言锁死。需记入 `API_FREEZE.md`。 |
| 2 | `*out_len <= len` 与 `out_cap >= len` 不可同时成立 | **API-GAP** | §2 | 头文件未声明"分块模式子块分片需 `out_cap >= 16*blocks`（即 `len+15`）"。实现按 EVP 规则返回 `BUFFER_TOO_SMALL` 不消费不写，安全但调用者会撞上。需在 Phase 9 文档补。 |
| 3 | 原地 + 残余 → `AEAD_ERR_OVERLAP` | **API-GAP** | §3 | 头文件只写 "in == out is supported"，未声明分块模式下有残余时必须拒绝。实现拒绝（防静默损坏），但调用者会撞上。需在 Phase 9 文档补。 |
| 4 | `AEAD_FLAG_CTR_LOW32` 回绕即耗尽 | **DOC-ONLY** | §4 | 实现与头文件语义一致；只是"可观测效果是计数器域 2^32 块"这一推论头文件没写。建议记入 `API_FREEZE.md`。 |
| 5 | `aead_cmac_fill_key()` 只支持 AES | **BLOCKER（本层已绕过；根因在 `src/soft/cmac_soft.c:aead_cmac_subkeys` 硬编码 AES，已上报便携核心负责人）** | §6 | 该原语无条件调用 `aead_aes_encrypt_block_soft()`，传入 SM4 轮密钥（`rounds=32`）会得到垃圾 K1/K2，SM4-CMAC 必然全错。`aead_key.c:158-171` 已用同一 doubling 自行计算 K1/K2 绕过，数学上等价于 `K1=dbl(E(K,0))=dbl(H)`、`K2=dbl(K1)`。`src/soft/` 未改（他人范围）。 |
| 6 | `AEAD_KEY_OFF_LSTAR` 定义为 `dbl(H)` | **DOC-ONLY（已裁决：RFC 为准，头文件注释勘误，实现按 ABI 填充，OCB 自行重算，槽位无人读取）** | §7 | RFC 7253 定义 `L_* = E(K,0)`、`L_$ = dbl(L_*)`；`aead_common.h:272-273` 的注释多了一次 doubling。实现按头文件字面填（`272=dbl(H)`、`288=dbl(dbl(H))`），与 `tests/aead/test_key_fixture.h:72/84` 一致；`src/aead/aead_ocb.c:11-18` 明确从 `H` 自行重算 RFC 常量，且 `src/aead/*.c` 对这些槽位零读取。 |
| 7 | `aead_pkcs7_unpad()` 对 `len < 16` | **API-GAP** | §9 | 头文件未定义短输入行为；实现按零填充块后缀做常数时间校验后返回 `AUTH_FAILED`。 |
| 8 | I9 一次性解密失败清零整个 `out` | **RESOLVED** | §10 | 流式层只清自己写过的部分，一次性包装层对整个 `out[0..out_cap)` 清零，满足 I9。测试锁定。 |

> 注：`AEAD_CIPHER_CHACHA20`（§5）与 `aead_key_init` 的 eager 计算（§8）不是
> 契约**不一致**，而是契约的**正确实现**，因此不占上表编号；保留章节以便审计
> 对照。

**级别含义**

* **BLOCKER** — 会导致数据损坏或安全漏洞，必须修或必须有明确绕过且通报根因责任人。
* **API-GAP** — 调用者会撞上，但头文件没写；行为是安全的，需在 Phase 9 用户文档里补充说明。
* **DOC-ONLY** — 头文件注释/命名有误而实现正确；需在 `API_FREEZE.md` 记录，不需改代码。
* **RESOLVED** — 已修复并有测试锁定。

---

## 1. `AEAD_STREAM_CTX_BYTES` 与头文件注释不一致

**头文件原文**（`include/aead/aead_modes.h`，streaming context 段落）：

```
 * Layout, 1472 bytes, align 64:
 *   header                    16
 *   embedded aead_key       1408
 *   IV / feedback register    16
 *   partial-block buffer      16
 *   byte counter               8
 *   position / flags           8
 *   pad                        0
 */
#define AEAD_STREAM_CTX_BYTES       448u
```

注释说 1472 字节、内嵌 `aead_key` 1408 字节；宏是 448，且
`include/aead/aead_common.h` 里 `AEAD_KEY_BYTES` 实际是 **384**（不是 1408）。
同样的过时注释也出现在 `aead_xts_ctx`（说 2752 / 1408×2，宏是 896）和
`aead_cmac_ctx`（说 1472，宏是 448）上。

**处理**：按宏（448）实现，因为宏才是 ABI。`src/modes/aead_stream.c` 里
用 `AEAD_STATIC_ASSERT(sizeof(aead_stream_layout) == AEAD_STREAM_CTX_BYTES)`
和逐字段 offset 断言锁死实际布局。实际布局（448 字节）：

| offset | size | field |
|---:|---:|---|
| 0 | 16 | header |
| 16 | 240 | embedded AES/SM4 round keys (`AEAD_AES_RK_BYTES`, not 1408) |
| 256 | 16 | IV / feedback register / CTR counter |
| 272 | 16 | residual input buffer (0..15 bytes) |
| 288 | 16 | CTR keystream block |
| 304 | 4 | full latched flag word |
| 308 | 1 | mode |
| 309 | 1 | dir |
| 310 | 1 | keystream position (0..15) |
| 311 | 1 | residual length (0..15) |
| 312 | 1 | failed |
| 313 | 1 | held-block-present |
| 314 | 1 | counter wrapped |
| 315 | 1 | pad |
| 316 | 4 | unused |
| 320 | 8 | total bytes fed |
| 328 | 16 | held plaintext block (padded decrypt) |
| 344 | 104 | reserved |
| **448** | | |

密钥不内嵌 1408 字节的 `aead_key`（那根本放不进 448），而是复制
`AEAD_AES_RK_BYTES`=240 字节的轮密钥区。头文件承诺的
"key is COPIED into the context at init, so the caller may clear the source
`aead_key` immediately" 仍然成立：240 字节轮密钥 + `rounds`/`cipher`/`backend`
足以驱动所有模式，源 `aead_key` 可以在 init 之后立刻清空（
`tests/modes/test_modes.c` 的 `modes_in_place_equals_out_of_place` 与
`modes_segmentation_invariance` 都在 init 后只用流上下文）。

---

## 2. `aead_stream_update()` 的 `*out_len <= len` 与 `out_cap >= len` 无法同时满足

**头文件原文**：

```
 * Process `len` bytes.  Any fragment length including 0 and non-multiples of
 * 16.  `*out_len` is always <= len; it is len except for padded ECB/CBC, which
 * may hold back up to 15 bytes, and XTS, which holds back up to 32.
 *
 *   out_cap must be >= len.  out_cap < len is AEAD_ERR_BUFFER_TOO_SMALL with
 *   nothing written.
```

**矛盾**：ECB/CBC 是分组模式，跨调用缓冲残余。考虑调用方每次喂 1 字节：

* 第 1..15 次调用：产出 0 字节，残余 1..15 字节。
* 第 16 次调用：`len == 1`，但补齐了一个完整块，**逻辑上必须产出 16 字节**。

此时 `*out_len <= len`（≤1）与"把这 16 字节写出去"不可能同时成立。三种出路：

| 方案 | 后果 |
|---|---|
| (a) 照写 16 字节 | 调用方按 `out_cap = len = 1` 分配时**缓冲区溢出** |
| (b) 把多余字节存进上下文 | 每次调用可新增至多 15 字节积压，**无界增长**，固定 448 字节上下文装不下 |
| (c) 返回 `AEAD_ERR_BUFFER_TOO_SMALL` 且不消费不写 | 调用方用更大缓冲区重试（EVP 文档也是这么要求的） |

**处理**：取 (c)，即与 OpenSSL `EVP_EncryptUpdate` 完全一致的规则：

* `out_cap >= len` —— 头文件的下限，**永远成立**；
* `out_cap >= 16 * blocks_available` —— 本次调用真正需要的空间；
* `*out_len <= out_cap` —— 绝不越界写。

因此**分段小于一个块**的调用方必须给 `out_cap >= len + 15`（EVP 文档：
"out must have inl + cipher_block_size - 1 bytes"）。除此之外 `*out_len <= len`
处处成立：CFB128/OFB/CTR 恰好 `*out_len == len`；ECB/CBC 只要本次分段
≥ 1 块，`*out_len <= len`。

**锁定测试**：`tests/modes/test_modes.c`

* `modes_segmentation_invariance` —— 用 {1,1,...}、{7,13,rest}、{16,16,rest}、
  {2,2,...}、{3,5,1,17,rest}、{15,1,15,1,rest} 六种分段方案，每种都按
  `out_cap = 剩余缓冲`（远大于 `len`）调用，结果与一次性调用逐字节相同。
* `modes_error_paths` —— `out_cap < len` 必须返回 `AEAD_ERR_BUFFER_TOO_SMALL`
  且 `*out_len == 0`、`out[0]` 未被写。

**为什么不在头文件里改**：任务明确禁止。EVP 的语义是可用的先例，且
`include/aead/aead_modes.h` 里 XTS 段落已经承认了"holds back up to 32"
这种同一类问题（XTS 的 `final` 也可能吐出多于最后一次 `update` 输入的量）。

---

## 3. `aead_stream_update()` 的 in-place 与 `out_cap >= len` 的相互作用

`in == out` 时，若本次分段小于一个块，补齐的块写回的位置会覆盖
**调用方尚未提供的下一段输入**（因为写游标领先读游标最多 15 字节）。
这不是实现缺陷，是"共享缓冲区 + 分组缓冲"的必然结果；EVP 用同一条
`inl + block_size - 1` 规则处理。

**处理（经实测修正，见下）**：实现保证 `out == in` 且**没有待处理残余**
（`buflen == 0`）时正确，此时每个块的输入与输出偏移完全重合，块先被复制到
局部再写回，不会破坏未读输入。

**残余非空时必须拒绝**：若上一次调用留下了 `buflen` 字节残余，本次补齐的
第一个块的输出**起点在 `out` 之前 `buflen` 字节**（它对应的是上一次调用已经
读走、但仍留在调用方连续缓冲区里的那几字节）。把该块写到 `out` 处会让整段
输出平移 `buflen` 字节，并踩掉本次尚未读取的输入。这是**变相的部分重叠**，
按头文件 "Partial overlap is AEAD_ERR_OVERLAP" 返回 `AEAD_ERR_OVERLAP`，
不消费、不写、上下文保持可用。

因此原地 + 小于一块的分片（ECB/CBC）会得到 `AEAD_ERR_OVERLAP`，而不是静默
错误密文。CFB128/OFB/CTR 的输出长度恒等于 `len`、无残余，原地永远可用。

判据用**残余字节数**而不是输出长度：填充解密的原地调用会合法地少输出一块
（最后一块留在 `hold` 里做填充校验），那种情况必须继续允许。

**锁定测试**：

* `modes_in_place_equals_out_of_place` —— 5 种模式 × 3 种长度 × 16 字节分段
  （≥1 块），`in == out` 与 out-of-place 逐字节相同。
* `modes_in_place_subblock_fragments` —— ECB/CBC × 3 种长度 × {1,3,7} 字节
  分段。接受两种合法结果：要么输出正确，要么 `AEAD_ERR_OVERLAP` 且
  `*out_len == 0`、整个缓冲区仍是原始明文（证明拒绝是干净的）；**禁止**
  "返回 `AEAD_OK` 但密文错误"。
* 变异 M5 删除该判据后，`modes_in_place_subblock_fragments` 立刻变红
  （18 处失败），证明这不是空转测试。


---

## 4. `AEAD_FLAG_CTR_LOW32` 的语义与"计数器耗尽"的关系

头文件只写：

```
/* CTR: increment only the low 32 bits and report exhaustion on wrap. */
#define AEAD_FLAG_CTR_LOW32             0x00000002u
```

以及

```
/* Bytes of keystream left before the CTR counter wraps.
 * CTR: the exact remaining byte count. */
AEAD_API uint64_t aead_ctr_remaining(const aead_stream_ctx *ctx);
```

**推论**：既然 LOW32 在低 32 位回绕时报告耗尽，那么**进位永远不可观测**
（回绕即耗尽，不会继续用进位后的计数器加密）。因此该标志的可观测效果是
**计数器域从 2^128 块变成 2^32 块**，而不是"第三块密文不同"。

**处理**：`stream_ctr_inc()` 在 LOW32 时只 `aead_inc_be32(reg+12)` 并返回
是否回绕；`stream_ctr_remaining_calc()` 在 LOW32 时按
`(2^32 - low32(reg)) * 16 + 尾字节` 计算，饱和到 `UINT64_MAX`。

**锁定测试**：`modes_ctr_low32_flag` —— 低字 = `0xFFFFFFFE`：

* 2 块（32 字节）两种模式密文相同；
* 第 3 块在 LOW32 下返回 `AEAD_ERR_COUNTER_EXHAUSTED`，默认模式正常产出；
* `aead_ctr_remaining()` 在 LOW32 下报 32，默认模式报 > 1000000；
* 第 2 块密文与手工构造的计数器 `0x11_FFFFFFFF` 一致。

---

## 5. `AEAD_CIPHER_CHACHA20` 没有 key schedule

头文件 `aead_key_init` 段落已明确：

```
 * Returns AEAD_OK, AEAD_ERR_NULL_PTR, AEAD_ERR_INVALID_ARG (cipher out of
 * range, or AEAD_CIPHER_CHACHA20, which has no schedule), ...
```

**处理**：`aead_key_init` 对 `AEAD_CIPHER_CHACHA20` 返回
`AEAD_ERR_INVALID_ARG` 并完全清零上下文；`aead_stream_init` 对 ChaCha20
key 返回 `AEAD_ERR_NOT_SUPPORTED`（ChaCha20 是 64 字节块的流密码，不属于
分组模式层）。**锁定测试**：`modes_key_init_errors`。

---

## 6. `aead_cmac_fill_key()` 只支持 AES

### 状态：BLOCKER —— 本层已绕过，根因在 `src/soft/`（已上报便携核心负责人）

`src/soft/cmac_soft.c:32` 的 `aead_cmac_subkeys()` **无条件**调用 AES 块函数：

```c
void aead_cmac_subkeys(uint8_t k1[16], uint8_t k2[16], const uint8_t *rk,
                       unsigned rounds)
{
    ...
    aead_aes_encrypt_block_soft(l, zero, rk, rounds);   /* 硬编码 AES！ */
    aead_cmac_dbl(k1, l);
    aead_cmac_dbl(k2, k1);
    ...
}
```

传入 SM4 调度时（`rk` 是 SM4 轮密钥、`rounds = 32`），SM4 的 `rk` 被当成
AES 轮密钥解释，结果是垃圾。**对 SM4-CMAC 必然全错。**

而 `src/core/aead_soft_internal.h:101` 的 `aead_cmac_fill_key()` 注释写的是
"Compute K1/K2 from the schedule already stored in `key`"，公共头
`aead_modes.h` 的 `aead_cmac_init` 也明确写 "`key` must be an AES or SM4
context"。所以契约要求支持 SM4，而实现只支持 AES。

**本层绕过**（`src/core/aead_key.c:158-171`）：

```c
if (cipher == AEAD_CIPHER_SM4) {
    /*
     * aead_cmac_fill_key() derives K1/K2 by running the AES block
     * function on the schedule, so it is only valid for AES.  SM4 CMAC is
     * still supported by the contract, so the values are written here
     * from the identical doubling (K1 = dbl(H), K2 = dbl(K1)).
     */
    memcpy((uint8_t *)key_ctx->opaque + AEAD_KEY_OFF_CMAC_K1, lstar, 16u);
    memcpy((uint8_t *)key_ctx->opaque + AEAD_KEY_OFF_CMAC_K2, ldol, 16u);
} else {
    aead_cmac_fill_key(key_ctx);
}
```

数学上等价：`K1 = dbl(E(K,0)) = dbl(H)`、`K2 = dbl(K1)`，与 CMAC 的定义完全
相同（`H = E(K,0^128)` 对 SM4 就是用 SM4 加密零块得到的）。

**归属**：`src/soft/` 是便携核心代理的范围，本任务不改。主代理已定位到具体
函数与行号（`aead_cmac_subkeys`），并下令该代理修根因。**根因修好之前，任何
绕过 `aead_key_init` 直接调用 `aead_cmac_fill_key()` 的代码仍会得到错误的
SM4 K1/K2。**

**锁定测试**：`modes_key_init_eager_constants` —— 对 AES-128/192/256 和 SM4
都验证 `H == E(K,0^128)`（通过公共 ECB 一次性 API 重算）、
`L_* == dbl(H)`、`L_$ == dbl(L_*)`、`K1 == L_*`、`K2 == L_$`。


---

## 7. `AEAD_KEY_OFF_LSTAR` / `AEAD_KEY_OFF_LDOL` 的命名偏移

### 状态：DOC-ONLY（已裁决）

**裁决（主代理，2026-10-21）：以 RFC 7253 为准，头文件注释是错的。**

`aead_common.h` 的布局表写：

```
 *   272      16   OCB L_* = dbl(E(K, 0^128))
 *   288      16   OCB L_$ = dbl(L_*)
```

RFC 7253（第 6、7 页）的权威定义是：

```
L_* = ENCIPHER(K, zeros(128))        ← 等于 H，不乘 2
L_$ = double(L_*)                    ← 等于 dbl(H)
L_0 = double(L_$)                    ← 等于 dbl(dbl(H))
```

即头文件的命名**偏移了一个 doubling**：注释里的 `L_*` 实际是 RFC 的 `L_$`，
注释里的 `L_$` 实际是 RFC 的 `L_0`。这是**头文件注释错误**，不是实现问题。

### 处理

**不动头文件**（ABI 冻结），实现保持现状：`aead_key_init` 按头文件**字面**
填充 —— offset 272 = `dbl(H)`、offset 288 = `dbl(dbl(H))`，与既有
`tests/aead/test_key_fixture.h:72/84` 完全一致。理由：

1. 头文件字面如此，且 `AEAD_KEY_OFF_LSTAR`/`AEAD_KEY_OFF_LDOL` 是 ABI 偏移量，
   不是语义名；
2. `src/aead/aead_ocb.c:11-18` 已明确记录它**不读**这两个槽位，而是从
   `H = E(K,0)` 自行重算 RFC 的三个常量：

   ```
   *   L_* = ENCIPHER(K, 0^128)
   *   L_$ = double(L_*)
   *   L_0 = double(L_$)
   *
   * NOTE ON THE PUBLIC KEY LAYOUT: include/aead/aead_common.h documents offset
   * 272 as "OCB L_* = dbl(E(K, 0^128))" and 288 as "L_$ = dbl(L_*)", i.e. both
   * slots are one doubling ahead of the RFC's names.  This file therefore
   * recomputes the three constants from H = E(K, 0) instead of reading those
   * slots, so the RFC's names mean what the RFC says.
   ```

3. `grep -rn "AEAD_KEY_OFF_LSTAR\|AEAD_KEY_OFF_LDOL" src include tests` 的全部
   命中只有：`src/core/aead_internal.h:66-67`（宏定义）、
   `src/core/aead_key.c:156-157`（**写**）、
   `tests/aead/test_key_fixture.h:72/84`（**写**）。`src/aead/*.c` 中
   **零读取**。

因此这两个槽位实际是 **write-only 且无人使用**，OCB 正确性不受影响。

**结论**：可以接受现状，但必须记录为"头文件注释与 RFC 不一致，实现按 ABI
填充，OCB 自行重算"。建议在 `API_FREEZE.md` 的勘误段落登记。

**锁定测试**：`modes_key_init_eager_constants` 按头文件的**字面**定义断言
272/288/304/320 四个槽位（即断言 272 = `dbl(H)`、288 = `dbl(dbl(H))`），
这样任何"顺手按 RFC 改正"的改动都会立刻变红，迫使改动者先读本节。


---

## 8. `aead_key_init` 的 eager 计算（审计要点 C43）

`aead_common.h`：

```
 * The per-key mode constants (H, L_*, L_$, K1, K2) are computed EAGERLY at
 * init, never lazily.  That is what makes a `const aead_key *` genuinely
 * immutable and therefore shareable across threads
```

**处理**：`src/core/aead_key.c` 在 `aead_key_init()` 里一次性算完
`H`、`L_*`、`L_$`、`K1`、`K2` 并写进上下文；之后没有任何路径会再写它。

**锁定测试**：`modes_key_init_eager_constants` 对同一密钥初始化**两个不同的
上下文**，断言 (a) 第二个上下文的全部 384 字节与第一个逐字节相同，
(b) 第一个上下文在第二次 init 之后**没有任何字节被修改**（快照对比）。
惰性实现会在第一次使用时才填常量，因此 (a) 会在首次使用后失败。

---

## 9. `aead_pkcs7_unpad()` 对短输入的处理

头文件只说 "Validate and strip. Constant-time with respect to the padding
contents. Returns `AEAD_ERR_AUTH_FAILED` for malformed padding"。PKCS#7 的
填充定义在完整块上，`len < 16` 的输入没有合法填充。

**处理**：`len < 16` 时把输入当作"零填充块的后缀"做同样的常数时间校验，
并要求声明的填充长度不超过调用方实际提供的长度；否则返回
`AEAD_ERR_AUTH_FAILED`。`len == 0` 同样返回 `AEAD_ERR_AUTH_FAILED`。

**锁定测试**：`modes_pkcs7_helpers`（`len == 0`）与
`modes_pkcs7_roundtrip_all_residuals`（填充字节 0 和 17 都被拒绝）。

---

## 10. 一次性解密失败时必须清零**整个** `out`

`aead_common.h` 不变式 I9：

```
 *   I9  On AEAD_ERR_AUTH_FAILED a one-shot decrypt zeroises the caller's
 *       whole out buffer before returning.
```

流式层只能清掉它自己写过的部分（最后一块被扣住不写），因此
`src/modes/aead_modes_oneshot.c` 在 `AEAD_ERR_AUTH_FAILED` 时对
`out[0..out_cap)` 整体 `aead_secure_zero()`。

**锁定测试**：`modes_pkcs7_roundtrip_all_residuals` 与 `modes_error_paths`
都用 `0x5A`/`0x77` 预填整个 `out`，断言失败后每个字节都是 0。
