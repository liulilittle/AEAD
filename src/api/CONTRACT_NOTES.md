# Phase 5 公共 API 补全 -- 契约不一致记录

`include/aead/*.h` 冻结，**未修改**。下面每条都是"头文件字面要求"与"可实现语义"之间
的取舍，以及锁定该行为的测试。编号只在本文内有效。

---

## 1. `aead_backend_use_counts()` / `aead_backend_force_poison()` 只在 `#ifdef AEAD_ENABLE_TEST_HOOKS` 里声明

**头文件**（`aead_cpu.h:120-139`）：两个函数都在 `#ifdef AEAD_ENABLE_TEST_HOOKS`
内声明，注释说"默认构建里根本没有这段代码"。

**问题**：这两个符号属于任务要求的公共符号集（缺一个就链接失败）。若定义也放进
同一个 `#ifdef`，默认构建就少了两个导出符号；若定义无条件存在，又与"默认构建不含"
的注释冲突。

**实现**：定义无条件存在（`src/core/aead_backend_hooks.c`），**行为**仍是 opt-in：

* 定义 `AEAD_ENABLE_TEST_HOOKS`（或测试构建的 `AEAD_TESTING`）时，
  `aead_backend_force_poison()` 武装 poison 后端并返回 `AEAD_OK`；
* 否则返回 `AEAD_ERR_NOT_SUPPORTED`，出厂构建无法被切进失败后端。

计数器表始终是 `AEAD_BACKEND_COUNT` 项（头文件要求）。poison id 0xFF 落在表外，
其计数记到 slot `AEAD_BACKEND_AUTO`——真实上下文永不 latch AUTO（派发规则 D2）。

**锁定测试**：`tests/api/test_api_core.c` 的 `api_backend_introspection`。

---

## 2. `aead_ghash_update()` 的"trailing partial block is zero-padded internally"

**头文件**（`aead_modes.h`，GHASH 段）：

```
 * Absorb data.  GCM semantics: a trailing partial block is zero-padded
 * internally and counted in the length accumulator.
```

**问题**：流式 `update()` 无法知道"尾部"在哪里。若每次 `update()` 都把当前残余
零填充后吸收，结果就依赖调用者的分片方式——这正是流式 API 要消除的缺陷。

**实现**：残余块留在上下文里，**只在 `final()` 零填充并吸收一次**。因此
"trailing partial block is zero-padded" 描述的是**结果**，不是**时机**：任意分片
（1/7/16/17 字节）得到的 GHASH 完全相同。

**另外**：GCM 的 AAD 在密文之前先补齐到块边界，而流式 GHASH 看到的是一条连续字节
流，无法插入这个边界。所以：

* `aead_ghash(h, aad, aad_len, ct, ct_len, out)`（一次性）**包含** AAD 补齐与
  64 位**大端**比特长度块，与 GCM 定义一致；
* 流式 `aead_ghash_update()` 只覆盖"喂进来的这些字节"，不含长度块——头文件对
  `aead_ghash()` 的说明（"Full GCM-style GHASH ... with the 64-bit big-endian
  length block"）正是把这两者区分开的依据。

**锁定测试**：`tests/api/test_api_mac.c` 的 `api_ghash_matches_gcm_tags`
（用 SP 800-38D 全部 96 位 IV 向量重算 tag，同时钉住大端长度块）与
`api_ghash_strict_and_mulx`（`update_strict` 拒绝非 16 倍数、拒绝已有残余）。

---

## 3. `aead_cmac_ctx` / `aead_xts_ctx` / `aead_stream_ctx` 的注释尺寸过时

**头文件**注释仍写 1472 / 2752 字节与"embedded aead_key 1408"，而宏是
448 / 896，且 `AEAD_KEY_BYTES` 实际是 384。

**实现**：一律按宏（宏才是 ABI），并用 `AEAD_STATIC_ASSERT` 把每个字段偏移锁死。
CMAC 上下文只复制 240 字节轮密钥区 + `cipher`/`rounds`/`backend`，足以独立运行，
所以"caller may clear the source aead_key immediately"仍然成立。
（同一条已在 `src/modes/CONTRACT_NOTES.md` 第 1 项登记。）

---

## 4. XTS 只支持 AES-128 / AES-256 / SM4，不支持 AES-192

**头文件**没有枚举允许的 XTS 密钥长度，只说"two independent initialised aead_key
contexts for the same 128-bit cipher"。

**实现**：`aead_xts_init*()` 接受 AES-128、AES-256 与 SM4，AES-192-XTS 返回
`AEAD_ERR_NOT_SUPPORTED`。理由：仓库里没有任何 AES-192-XTS 的 CAVP 向量
（`tests/vectors/kat_aes_xts.h` 只有 XTSGenAES128 与 XTSGenAES256），注册表也没有
该条目；无向量支持的路径不进公共 API。

**锁定测试**：`tests/api/test_api_xts.c` 的 `api_xts_errors`（混合 cipher 与
非 AES/SM4 密钥都返回 `AEAD_ERR_INVALID_ARG` / `AEAD_ERR_NOT_SUPPORTED`）。

---

## 5. XTS 的 α 乘不是 `aead_dbl_128()`

**头文件**（`aead_modes.h`，XTS 段）只说"tweak = E(key2, data_unit_index_LE)"，
没有说明 α 乘的字节序。

**实现**：tweak 是 128 位**小端**整数（与 data unit number 同一编码，也是
IEEE 1619 / CAVP / OpenSSL 的编码），所以乘 x 是"向高字节索引进位、bit 127 溢出时
把 0x87 折回 **byte 0**"。

`aead_dbl_128()` 是 SP 800-38B 的 **大端** dbl()（CMAC/OCB 用），同一个多项式、
相反的字节序。复用它会从第二个块起全错，但**仍能自洽往返**——所以守卫必须是
KAT（CAVP + OpenSSL 16..80 逐字节对比），不是 round trip。

**锁定测试**：`tests/api/test_api_xts.c` 的 `api_xts_cavp` 与
`api_xts_openssl_lengths_16_80`。

---

## 6. `aead_chacha20_keystream()` 与 `update()` 的 out_cap 语义

**头文件**：`keystream` 只写"`out_cap` must be >= len"；`update` 写
"`in == out` supported; partial overlap is `AEAD_ERR_OVERLAP`"。

**实现**：两者共用同一套校验（NULL / `out_cap` / 部分重叠 / 计数器耗尽），
`keystream()` 不做异或、`update()` 做；两者共享计数器与块内位置，可任意交错
（交错结果与一次性相同，已测）。`len == 0` 是纯 no-op，允许 NULL 指针（不变式 I7）。

**锁定测试**：`tests/api/test_api_chacha20.c` 的 `api_chacha20_rfc8439`
（含交错）、`api_chacha20_segmentation_invariance`、`api_chacha20_errors`。

---

## 7. `aead_poly1305_final()` 不清空上下文

**头文件**：`final` 段写"The context is NOT wiped, so the caller can compare the
tag and then call clear()"。

**实现**：按字面执行——`final()` 只置 finalised 标志，算术状态保留；之后任何
`update()`/`final()` 返回 `AEAD_ERR_STATE`；`clear()` 才擦除。一次性
`aead_poly1305()` 与 `aead_poly1305_verify()` 内部自带 `clear()`。

**锁定测试**：`tests/api/test_api_poly1305.c` 的 `api_poly1305_state_rules`。

---

## 8. `aead_version_string()` 返回 "0.0.0" —— 已修复（由父代理执行）

**原状态**：实现（`src/core/aead_placeholder.c`）返回 `"aead 0.0.0"`，而
`aead_version.h:17` 定义 `AEAD_VERSION_STRING "1.0.0"`。**两个**测试把错误值钉死了：
`tests/smoke/test_smoke.c:28` 断言含 `"0.0.0"`，`tests/cxx/test_cxx_link.cpp:26`
断言前缀 `"aead "`。测试在保护 bug，而不是保护契约。

**修复（父代理执行）**：

- `src/core/aead_placeholder.c`：`return AEAD_VERSION_STRING;`（从公共头取值，
  不再重述字面量，防止再次漂移）；
- `tests/smoke/test_smoke.c`：改为 `strcmp(v, AEAD_VERSION_STRING) == 0`，并增加
  `aead_version_number() == AEAD_VERSION_NUMBER`、`aead_abi_version() == AEAD_ABI_VERSION`；
- `tests/cxx/test_cxx_link.cpp`：同样改为对比 `AEAD_VERSION_STRING` 并加版本号断言。

**运行时验证**：`version_string = 1.0.0`、`version_number = 0x010000`、
`abi_version = 1`、`check_abi = ok`。

**教训**：测试若硬编码当前输出，它是变更检测器而非规格；契约值必须对比头文件宏。
（第一次只改了 smoke 就重建，`cxx_link` 立刻红——同一 bug 的第二个钉死点。）

---

## 9. poison 后端的命中计数落在 slot 0

**头文件**：计数器"indexed by aead_backend (AEAD_BACKEND_COUNT entries)"，而 poison
id 是 0xFF，在表外。

**实现**：`aead_backend_note_use()` 把越界 id 记到 slot `AEAD_BACKEND_AUTO`（0）。
没有真实上下文会 latch AUTO（D2），所以该 slot 本来永远为 0，用它承接 poison 计数
既保持了"恰好 `AEAD_BACKEND_COUNT` 项"的表尺寸，又让测试能观察到 poison 命中。

**副作用（已处理）**：`aead_backend_force_poison()` 是单向的，武装后**同一进程内后续
所有**新上下文都会 latch poison。`tests/api/test_api_core.c` 的
`api_backend_introspection` 原先武装后不解除，污染了同进程后续测试（表现为后续
`aead_key_init_ex()` 全部拿到 poison）。现在该测试末尾调用内部
`aead_backend_poison_disarm()`（`src/core/aead_api_internal.h` 声明，非公开 ABI）。

---

## 10. 每内核计数器：已改为按"实际执行的内核"计数（覆盖全部模式）

**头文件**（`aead_cpu.h`）原文：

> Per-KERNEL-INVOCATION counters, indexed by aead_backend (AEAD_BACKEND_COUNT
> entries).  Incremented inside each kernel body, not at context creation, so a
> dispatcher that latches VAES and calls the portable kernel does NOT increment
> the VAES entry (shared defect S1).

**判定**：契约要求的是**内核级**（per-kernel-invocation）计数，不是"后端级"、
也不是"公共入口级"。两个推论：

1. 计数必须归给**真正执行的内核**，不能归给上下文 latch 的 backend——否则正是 S1。
2. 必须覆盖**所有**经内核表派发的模式，否则计数器会误导用户（GCM 在跑，SOFT 槽
   却一直是 0）。

**原实现的问题**：Phase 5 各入口在**派发点**按 `h->backend` 递增。这既漏掉全部
`src/aead/*.c`（GCM/CCM/EAX/OCB/SIV/GCM-SIV/CCP 经
`aead_cipher_encrypt_block()` → `aead_ops_for()->aes_encrypt_block`），又在
"latch 的 backend 无表、`aead_ops_for()` 回落到 SOFT"时把执行记到错误的槽（S1）。

**现实现**（`src/core/aead_dispatch.c`）：`aead_soft_ops` 的 9 个成员指向计数 shim
（`soft_count_*`），shim 在**调用内核之后**递增 `AEAD_BACKEND_SOFT`。理由：

- 表是**唯一**的汇聚点：GCM/CCM/EAX/OCB/CMAC/XTS/块原语全部经 `aead_ops_for()`
  取函数指针，因此插桩在这里一次即覆盖全部模式，且**不改** `src/aead/*.c`、
  `src/soft/*`（其他代理范围）；
- 计数发生在**内核调用内**（shim 包裹内核），所以"选中但未调用"的内核不会被计数；
- 无测试钩子的发布构建里 shim 不存在（`#if` 分支直接放裸内核），零额外调用、
  零原子操作、零计数表——符合 "the default build contains none of this code"；
- Phase 5 入口里的重复计数已删除（`aead_block_api.c`、`aead_xts.c` 的
  `aead_backend_note_use` 调用），避免同一次内核执行被记两次。

**仍然存在的边界**（诚实记录）：`src/aead/aead_siv.c`（4 处）与
`aead_gcm_siv.c`（3 处）直接调用 `aead_aes_encrypt_block_soft()`，绕过
`aead_ops_for()`，因此不计入。这些文件属其他代理范围；补法是在其调用点改为经
`aead_cipher_ref` 派发，或由所有者在内核体内加计数。

**锁定测试**：`tests/api/test_api_core.c` 的
`api_use_counts_cover_table_dispatched_modes`（GCM 必须让 SOFT 槽增长；Poly1305
同样；`aead_key_init()` 必须**不**增长）与
`api_use_counts_follow_executed_kernel_not_latch`（VAES 无表时必须拒绝 latch，
SOFT 执行只动 SOFT 槽）。

---

## 11. GHASH 公共 API 忽略 `AEAD_FORCE_BACKEND`（文档化，行为未改）

**头文件/契约**：`aead_cpu.h` 说 `AEAD_FORCE_BACKEND`（经 `aead_backend_force()`
或环境变量）"forces every context created afterwards to use `backend`"。

**问题**：GHASH 公共入口 `aead_ghash_init()`（`src/modes/aead_mac_api.c`）与一次性
`aead_ghash()` 用 `aead_backend_best()`  latch 后端。`aead_backend_best()`
（`src/core/aead_cpu.c:577`）只返回 `g_cpu_best`（`aead_cpu_pick_best()` 按 CPU
特性选出的最优后端），**不读** `g_forced`；只有 `aead_backend_resolve()`
（`src/core/aead_dispatch.c:444`）才套用 force。因此 GHASH 永远 latch CPU 最优
后端，调用方**无法**经公开 API 把 GHASH 强制到便携内核（例如做后端 parity 或
计数器核对）。

**实测**（`build/opt-ghash-sec`，本机 best=gfni）：`aead_backend_force(SOFT)`
后 `aead_ghash_init()`+`aead_ghash_update()` 仍使 gfni 槽 +1，SOFT 槽不因 force
而变动。

**处理**：**记录，不改行为**。理由：

1. 改行为需把 latch 换成 `aead_backend_resolve(AEAD_BACKEND_AUTO, &b)`，而
   `resolve()` 在 `AEAD_FORCE_BACKEND` 命名了不可用后端时返回
   `AEAD_ERR_BACKEND_UNAVAILABLE`（`aead_cpu.c:469-481`），会让 GHASH init
   在坏环境下失败——这是既有测试（`test_api_core` 的 env 用例）可能撞上的语义
   变化，超出"次要问题"范围。
2. 无测试覆盖"强制 GHASH 后端"，改了也没有锁定测试。
3. 便携路径仍可用 `aead_ghash_mul()`（按构造是 bit-serial）到达。

**锁定测试**：无（行为未改）。若日后改为套用 force，需同时补一个"force(SOFT)
后 GHASH 走 SOFT 槽"的测试。

**同一整改（SP2 双审）附带修正**：GHASH 流式入口原先在 `ghash_absorb()` 之后
额外调用 `aead_backend_note_use(AEAD_BACKEND_SOFT)`，与内核 shim 重复（soft
latch 时双记，加速 latch 时把加速内核的工作错记到 SOFT，即 S1）。已删除
（`src/modes/aead_mac_api.c` 的 `aead_ghash_update/_strict/_final`），与
`aead_block_api.c`/`aead_xts.c` 的既有清理一致；计数统一由内核表 shim 负责。
`aead_ghash_mul()`/`aead_polyval_*` 的 `note_use` 保留：它们直接调用便携内核
（不经 `aead_ops_for()`），没有 shim 可记，删掉会让这些入口完全不计。
