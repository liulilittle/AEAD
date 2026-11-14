# aead — 零依赖 AEAD 密码库 / Zero-dependency AEAD library

简体中文 | [English](README.en.md)

---

## 这是什么 / What this is

`aead` 是一个 C99 密码库，提供认证加密（AEAD）、分组密码模式、摘要、MAC、
密钥派生与后量子算法。它**不依赖任何第三方库**，不使用 `malloc`，不读环境变量，
不调用 `abort`/`exit`。

`aead` is a C99 cryptography library providing authenticated encryption (AEAD),
block-cipher modes, digests, MACs, key derivation and post-quantum algorithms.
It has **no third-party dependencies**, never calls `malloc`, never reads the
environment in a default build, and never calls `abort`/`exit`.

所有上下文（context）都是**固定大小的公开结构**，按值分配在调用方栈上。
不存在隐藏分配，也不存在“必须先初始化全局状态”的前置条件。

Every context is a **fixed-size public struct**, allocated by value on the
caller's stack. There is no hidden allocation and no mandatory global
initialisation step.

---

## 特性 / Features

| 类别 / Category | 内容 / Contents |
| --- | --- |
| AEAD | AES-GCM、AES-CCM、AES-EAX、AES-OCB、AES-SIV、AES-GCM-SIV、ChaCha20-Poly1305、XChaCha20-Poly1305、SM4-GCM、SM4-CCM |
| 分组模式 / Block modes | ECB、CBC、CFB128、OFB、CTR（AES 与 SM4）、XTS + 密文窃取 |
| 分组原语 / Block primitives | AES-128/192/256、SM4 |
| 流密码 / Stream cipher | ChaCha20、XChaCha20、HChaCha20 |
| MAC | HMAC-SHA256、CMAC-AES、CMAC-SM4、Poly1305、GHASH、POLYVAL |
| 摘要 / Digests | MD5、SHA-1、SHA-224/256/384/512、SHA-512/224、SHA-512/256、SHA3-224/256/384/512、SHAKE128/256、BLAKE2b、BLAKE2s（共 16 个） |
| KDF | HKDF-SHA256（提取 + 展开，含流式展开） |
| 后量子 / Post-quantum | ML-KEM-512/768/1024（FIPS-203）、ML-DSA-44/65/87（FIPS-204）、SLH-DSA 12 个参数集（FIPS-205） |
| C++ | `include/aead/aead.hpp`，header-only，C++11 起，零开销 RAII |
| 后端 / Backends | soft、AES-NI、AVX2、VAES、AVX-512、GFNI、AArch64 NEON/CE |

---

## 平台支持 / Platform support

| 平台 / Platform | 状态 / Status |
| --- | --- |
| x86-64 Linux（GCC / Clang） | 已测试 / Tested |
| x86-64 Windows（MSVC） | 已测试 / Tested（`/W4 /WX`） |
| AArch64 Linux（GCC / Clang 交叉编译 + QEMU） | 已测试 / Tested |
| s390x（大端 / big-endian） | 已构建并验证端序 / Built and endian-verified |
| C99 严格模式 | 必需 / Required（`-std=c99`，无 GNU 扩展） |

上下文大小在 ILP32、LP64、LLP64 上完全一致：结构体只含 `uint8_t[N]` 与
定宽标量。详见 [PORTABILITY.md](PORTABILITY.md)。

Context sizes are identical on ILP32, LP64 and LLP64: structs contain only
`uint8_t[N]` and fixed-width scalars. See [PORTABILITY.md](PORTABILITY.md).

---

## 快速开始 / Quick start

### C

```c
#include <aead/aead.h>

uint8_t key_bytes[16], nonce[12], tag[16];
aead_key key;
aead_status st = aead_key_init(&key, AEAD_CIPHER_AES_128, key_bytes, 16);
if (st != AEAD_OK) { /* handle */ }

st = aead_gcm_seal(&key, nonce, 12, NULL, 0, pt, pt_len, ct, ct_cap, tag, 16);
aead_key_clear(&key);
```

### C++

```cpp
#include <aead/aead.hpp>

aead::key key;
aead_status st = aead::key_init(key, AEAD_CIPHER_AES_128, key_bytes, 16);
aead::aead_cipher gcm = aead::aead_cipher::of(key, AEAD_MODE_GCM, 16);
st = gcm.seal(nonce, 12, aad, aad_len, pt, pt_len, ct, ct_cap, tag, 16);
// aead::key zeroises itself at end of scope
```

可编译的完整示例见 `docs/snippets/`，由 `scripts/check-doc-snippets.sh` 在每次
运行时编译并执行。完整用法见 [guide/quickstart.zh.md](guide/quickstart.zh.md)。

Complete, compilable examples live in `docs/snippets/` and are compiled and
executed by `scripts/check-doc-snippets.sh`. See
[guide/quickstart.en.md](guide/quickstart.en.md).

---

## 构建 / Build

```sh
bash scripts/build-wsl.sh release native          # GCC, native x86-64
bash scripts/build-wsl.sh release native --compiler clang
bash scripts/build-wsl.sh release aarch64         # cross + QEMU
ctest --test-dir build/wsl-release-native --output-on-failure
```

CMake 目标 / CMake targets：

| 目标 / Target | 说明 / Description |
| --- | --- |
| `aead` | 静态库（C99）/ static library |
| `aead::aead` | 同上，别名 / alias |
| `aead_shared` | 共享库（`-DAEAD_BUILD_SHARED=ON`） |
| `aead_cxx` | header-only C++11 INTERFACE 目标，自动链接 `aead` |
| `aead::cxx` | 同上，别名 / alias |

详见 [build.md](build.md)。

---

## 性能摘要 / Performance summary

TSC cycles/byte，64 KiB，本机 AMD Ryzen 9 7945HX（WSL2），中位数或最小值，
与 OpenSSL 3.0.13 同进程 A/B 对比。**完整表格与方法学见
[performance.md](performance.md)。**

TSC cycles/byte at 64 KiB on the reference machine (AMD Ryzen 9 7945HX, WSL2),
same-process A/B against OpenSSL 3.0.13. **Full tables and methodology are in
[performance.md](performance.md).**

比值列是**吞吐比 = 本库/OpenSSL**，大于 1.00 表示本库更快。cpb 列是 TSC
每字节周期数（越小越好）。

| 算法 / Algorithm | 本库 cpb | OpenSSL cpb | 比值 | |
| --- | --- | --- | --- | --- |
| AES-128-CTR | 0.124 | 0.202 | **1.63x** | 更快 |
| AES-128-CBC 加密 | 1.302 | 1.292 | 0.99x | 持平（串行模式） |
| AES-128-CBC 解密 | 0.109 | 0.163 | **1.49x** | 更快 |
| AES-128-XTS | 0.174-0.194 | 0.197-0.330 | **1.15-1.37x** | 更快 |
| AES-128-GCM | 0.214 | 0.157 | **0.70x** | 更慢 |
| ChaCha20-Poly1305 | 0.497 | 0.519 | **1.04x** | 更快 |
| SM4-CTR（GFNI 16 路） | — | — | **6.57x** | 更快 |
| SHA-256 | 1.11 | 1.13 | **1.02x** | 持平 |
| BLAKE2b | 1.87-2.07 | 2.06-2.25 | **1.08-1.11x** | 更快 |
| SHA-512 | 3.42-3.69 | 2.29-2.52 | 0.66-0.68x | 更慢 |
| SHA3-256 | 6.40 | 4.15 | 0.65x | 更慢 |
| SHA3-512 | 12.74 | 7.85 | 0.62x | 更慢 |
| MD5 | 3.24 | 2.69 | 0.83x | 更慢 |
| SHA-1 | 1.16 | 1.07 | 0.92x | 更慢 |
| BLAKE2s | 6.09 | 3.82 | 0.63x | 更慢 |

**必须知道的限制 / Limitations you must know：**

- **AES-GCM 比 OpenSSL 慢 1.40 倍（0.214 vs 0.157 cpb）。** 融合内核里 GHASH 与
  CTR 仍是两趟，因为 32 块组需要 27 个活跃 zmm、而架构寄存器只有 32 个，于是溢出
  且两条流串行化——实测重叠率 1.4%，OpenSSL 是 44%。三种重构都试过并实测，全部
  更差。GHASH 单独是 1.24x、CTR 单独比 OpenSSL 快 1.6 倍，所以差距全在融合上。
  （早期曾因 `gcm_ghash_block()` 直接调用 `aead_ghash_soft()`、绕过后端分派表
  而是 1500 倍缺陷，之后是 2.14x。）
- **独立 `aead_chacha20_*` API 现已走后端分派**（实测 0.14 cpb），与融合的
  ChaCha20-Poly1305 路径一致，不再是过去 5.7 cpb 的纯软件路径。
- **SHA-512 家族约 0.66-0.68x OpenSSL。** 这是实测确认的架构限制而非推测：2 路
  交错原型实测 1.00-1.03x，因为这台机器的两个整数 ALU 已被单流吃满，没有空闲发射
  槽。`-mbmi2`（把每块 480 次 `ror` 换成 `rorx`）只值 1.2%，不足以新增一条 ISA
  阶梯。
- **SHA3/SHAKE 约 0.56–0.66x**、**MD5 约 0.83x**、**SHA-1 约 0.90x**、
  **BLAKE2s 约 0.63x**。
- **ML-KEM / ML-DSA 无本地参考实现可对比**，正确性依据是官方 FIPS KAT。
  未做 Montgomery/Barrett 优化，比优化实现慢约 2 倍。
- **SM4 便携路径使用查表 S-box（非常数时间）**；只有 GFNI 与 AArch64 SM4E
  路径是常数时间。**AES 便携路径无表，是常数时间。**

- **AES-GCM is 1.40x slower than OpenSSL (0.214 vs 0.157 cpb).** Our fused kernel
  achieves only 1.4% overlap between AES and GHASH, against OpenSSL's 44%, because
  a 32-block group needs 27 live zmm against 32 architectural registers. Three
  restructurings were measured and all were worse. GHASH alone is 1.24x and CTR
  alone is 1.6x faster than OpenSSL. (Earlier states: 1500x with the dispatch
  bypass, then 2.14x.)
- **The standalone `aead_chacha20_*` API now dispatches through the backend**
  (0.14 cpb), matching the fused path.
- **SHA-512 family is ~0.66-0.68x OpenSSL.** Verified architectural: a 2-stream
  interleaved prototype measured 1.00-1.03x (throughput-bound, no idle issue slot),
  and `-mbmi2`/`rorx` is worth 1.2%.
- **SHA3/SHAKE ~0.62-0.65x**, **MD5 ~0.83x**, **SHA-1 ~0.92x**,
  **BLAKE2s ~0.63x**.
- **ML-KEM / ML-DSA have no local reference implementation to compare against**;
  correctness rests on the official FIPS KATs. No Montgomery/Barrett
  optimisation, so roughly 2x slower than an optimised implementation.
- **The SM4 portable path uses table lookups (not constant time)**; only the
  GFNI and AArch64 SM4E paths are constant time. **The AES portable path has no
  tables and is constant time.**

---

## 文档 / Documentation

| 文档 / Document | 内容 / Contents |
| --- | --- |
| [guide/quickstart](guide/quickstart.zh.md) | 最小可用示例 / minimal working example |
| [guide/streaming](guide/streaming.zh.md) | 流式用法与分片规则 / streaming and fragmentation |
| [guide/backends](guide/backends.zh.md) | 三级回退阶梯、强制后端、CPU 特性表 |
| [guide/post-quantum](guide/post-quantum.zh.md) | ML-KEM / ML-DSA 用法与注意事项 |
| [guide/digests](guide/digests.zh.md) | 摘要库与 XOF |
| [guide/security](guide/security.zh.md) | 安全模型、常数时间、清零、错误处理 |
| [api/](api/) | 27 个公共头的逐函数参考 / per-header reference |
| [build.md](build.md) | 构建与测试 / build and test |
| [performance.md](performance.md) | 性能报告与方法学 / performance report |
| [PORTABILITY.md](PORTABILITY.md) | 跨平台与端序保证 / portability and endianness |

---

## 安全模型摘要 / Security model in brief

- **不检测弱密钥，不检测 nonce 重用**：这两件事是调用方的责任，库不代劳，
  也无法代劳（库是无状态的）。
- **认证失败时一次性解密清零整个输出缓冲区**，而不只是 `in_len` 字节。
- **流式解密输出的字节是暂定的**：`final_decrypt()` 返回 `AEAD_OK` 之前不可
  采信。需要在失败时绝不暴露明文，请用一次性 API 或两遍法
  （`AEAD_FLAG_VERIFY_ONLY`）。
- **SIV 是确定性的**：nonce 重用只影响相同消息的机密性，从不影响真实性。
- **XTS 不提供任何认证**：修改后的密文会静默解出修改后的明文。
- **ML-DSA 签名不是常数时间**（拒绝采样循环依赖秘密值）。

详见 [guide/security.zh.md](guide/security.zh.md)。

- **No weak-key or nonce-reuse detection**: both are the caller's job, and the
  library cannot do them (it is stateless).
- **A failed one-shot decrypt zeroises the entire output buffer**, not just
  `in_len` bytes.
- **Streaming decrypt output is tentative** until `final_decrypt()` returns
  `AEAD_OK`. Use the one-shot API or the two-pass `AEAD_FLAG_VERIFY_ONLY`
  recipe when plaintext must never be observable on failure.
- **SIV is deterministic**: nonce reuse degrades confidentiality for identical
  messages only, never authenticity.
- **XTS provides no authentication**: a modified ciphertext silently decrypts
  to modified plaintext.
- **ML-DSA signing is not constant time** (the rejection-sampling loop depends
  on secret values).

See [guide/security.en.md](guide/security.en.md).

---

## 许可 / License

CC0-1.0（版权放弃）。每个源文件头部均有声明。

CC0-1.0 (copyright waived). Each source file carries the declaration.
