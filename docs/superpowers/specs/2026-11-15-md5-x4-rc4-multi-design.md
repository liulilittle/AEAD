# 设计：MD5 x4 与 RC4 multi 内部批量内核（2026-11-15）

> 依据：用户决策（轮 447）「同时新增 MD5 x4 + RC4 multi」。
> 前置：brainstorming HARD-GATE（新功能须先批准设计）。
> 关联：`docs/reports/DELIVERY-GAP-AUDIT.md` #29/#33。

## 1. 意图与理由

`delivery.md` #29（MD5 单流无真 ISA 加速）与 #33（RC4 多流内核无调用者）经
核实为**未实现**（内核不存在）。用户要求新增这两个内核。

目标：**交付可用、正确、可验证的内核实现**，但**不扩公开 API**
（`API_FREEZE.md` 11 头文件/208 函数保持冻结）。

## 2. 目标 / 非目标 / 反目标

**目标**
- G1 `src/x86/md5_avx2.c`：4 路并行 MD5 压缩（AVX2），与 `aead_md5_compress_bulk`
  逐字节相同。
- G2 `src/x86/rc4_multi_avx2.c`：4 流并行 RC4 keystream（AVX2），与
  `aead_rc4_crypt`/`aead_rc4_keystream` 逐字节相同。
- G3 内部接线：内核经 `AEAD_DIGEST_BACKEND` / 内部批量入口可达，并有三档证据
  （静态指令计数 / 门控 0↔1 / 执行计数）。
- G4 常驻测试：KAT 逐字节相同 + 门控 + 执行计数 + 变异红→绿。

**非目标**
- 不改公开 API（不新增导出函数/结构体）。
- 不改 RC4/MD5 单流默认路径的行为。
- 不追求「超过 OpenSSL」的 MD5 性能（串行链，x4 的收益限于批量场景）。

**反目标**
- 虚假接线（内核存在但永不执行，或执行了不记账）。
- 扩冻结 API 以「暴露」内核。
- 无变异证据的正确性声明。

## 3. 约束

- 仅 x86-64（`AEAD_ARCH_X86_64`）；其他架构不受影响。
- 编译标志：`_avx2.c` → `-mavx2 -maes -mpclmul`（CMakeLists.txt:280-281）。
- 命名遵循现有约定（`src/x86/<alg>_<isa>.c`）。
- 公开符号不进 `include/`；内部符号进 `src/core/*.h`（非公开）。

## 4. 方案（三选一，已选 A）

| 方案 | 内容 | 取舍 |
| --- | --- | --- |
| **A（选）** | 内部批量内核 + 内部入口 + 常驻测试 | 不扩 API；内核可验证；收益限于批量 |
| B | 扩公开 API 暴露多流接口 | 破坏 API_FREEZE；需改 11 头文件；收益不明确 |
| C | 只写内核不接线 | 重蹈 #33 覆辙（死内核） |

**A 的理由**：#33 的根因是「内核存在但无调用者」；A 直接消除该根因
（接线 + 计数），同时不触碰冻结契约。B 的 API 扩张需用户另行授权。

## 5. 实现要点

### 5.1 MD5 x4（`src/x86/md5_avx2.c`）
- 复用 `md5_soft.c` 的 64 步序列（`aead_md5_t[64]` 常量 + F1..F4 + 移位表）。
- 4 路状态存于 `__m256i`（8 lane 中用 4 路 × 2 组，或 4×xmm 配对）。
- 轮函数全向量：`F1..F4` 用 AND/ANDNOT/XOR；`rotl` 用 `vpslld+vpsrld+vpor`。
- 入口：`void aead_md5_compress4_bulk(uint32_t st4[16], const uint8_t *data,
  size_t nblocks)`（每路独立 64 字节块）。

### 5.2 RC4 multi（`src/x86/rc4_multi_avx2.c`）
- 4 个独立 RC4 状态（S-box 256B × 4）；keystream 生成 4 路并行。
- **注意**：RC4 的 PRGA 是**状态依赖串行**（`j += s[i]` 后交换），无法向量化
  单流；多流并行的收益来自 4 个独立上下文交错（非单流向量化）。
- 入口：`void aead_rc4_multi4_xor(const uint8_t *k[4], size_t klen,
  const uint8_t *in, size_t len, uint8_t *out)`（4 个不同密钥/或同密钥 4 段）。
- 语义必须与 `aead_rc4_crypt` 逐字节相同（每路独立）。

### 5.3 接线与计数
- 在 `src/core/aead_digest_internal.h` / `aead_internal.h` 声明内部入口。
- 新增 `tests/x86/test_md5_x4.c`、`tests/x86/test_rc4_multi.c`：KAT + 门控 +
  执行计数。
- 记账：沿用 `aead_backend_note_use()` 模式（若适用）或测试侧计数断言。

## 6. 验证（怎么验）

| 项 | 方法 | 判据 |
| --- | --- | --- |
| 正确性 | 逐字节比对 soft vs 向量（全长度含非对齐尾） | 0 差异 |
| 门控 | 关闭 ISA（`AEAD_FORCE_BACKEND=soft`）→ 执行计数 0 | 0↔1 |
| 执行 | 开启 → 内核真跑（计数器 >0 / `objdump` 助记符） | >0 |
| 变异 | 改坏轮常量/移位 → 测试全红；还原全绿 | RED→GREEN |
| 回归 | native ctest 68/68 + aarch64 66/66 | 全绿 |
| 性能 | `bench_digest` / RC4 批量对比（记录，不作硬门） | 仅记录 |

## 7. 留给实现者的判断

- 具体 lane 布局（ymm 8 lane vs xmm 4 lane）由实现者按实测选择（参考
  `chacha20_avx2.c` 的「实测而非假设」注释风格）。
- RC4 multi 的密钥/分段语义（4 密钥 vs 1 密钥 4 段）由实现者定，但必须在
  测试中逐字节对齐 soft。

## 8. 风险

- RC4 PRGA 串行依赖 → 单流向量化不可行；多流并行仅在**多上下文**场景有效。
  若用户期望「单流加速」，本设计**不满足**（须在验收时明确）。
- MD5 x4 在单流 API 下不可达（同 SHA-512 的批量限制）。
