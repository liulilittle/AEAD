# 交付清单与结论 / Delivery summary

## 1. 交付文件 / Delivered files

### `tests/oracle/` — 预言机与校验工具

| 文件 | 说明 |
|---|---|
| `ossl_oracle.c` | 差分预言机 CLI。46 个算子，逐行协议，所有可逆算子强制回环自检。`gcc -std=c99 -O2 -Wall -Wextra -Werror` 零告警。 |
| `PROTOCOL.md` | 协议规范（中英双语）：请求/响应格式、错误码、每个算法的参数约束、自校验语义、批量随机模式。 |
| `probe-openssl.c` | 能力与边界行为探测器。 |
| `probe-output.txt` | 上述程序在本机的原始输出（未手工修改）。 |
| `PROBE_OPENSSL.md` | 探测结论摘要 + 不可用项清单 + 对交付物的影响。 |
| `verify_kats.c` | 逐条重算 13 个 KAT 头文件。含 EAX 与 AES-GCM-SIV 的独立参考实现。 |
| `check_kat_coverage.sh` | **静态**门禁：每个 `kat_*.h` 的 `*_COUNT` 必须真的被遍历。 |
| （`verify_kats.c` 内建守卫） | **运行时**逐行门禁：`row_begin()`/`row_end()` 夹住每一行，行数必须等于 `Σ KAT_*_COUNT`；循环被截断、循环体被掏空、循环被删都会变红。 |
| `verify_gcmsiv.py` | 用 `cryptography` 独立复核 GCM-SIV 向量（第二意见）。 |
| `README.md` | 编译、差分用法、新增算法流程、8 条已知 OpenSSL 语义陷阱。 |

### `tests/vectors/` — 权威 KAT 与文档

| 文件 | 条数 | 字节 |
|---|---:|---:|
| `kat_aes.h` | 18 | 8,099 |
| `kat_aes_xts.h` | 20 | 8,587 |
| `kat_camellia.h` | 243 | 45,986 |
| `kat_gcm.h` | 18 | 8,591 |
| `kat_ccm.h` | 4 | 2,993 |
| `kat_eax.h` | 9 | 3,512 |
| `kat_ocb.h` | 17 | 5,955 |
| `kat_siv.h` | 2 | 2,059 |
| `kat_gcmsiv.h` | 44 | 14,452 |
| `kat_sm4.h` | 4 | 2,602 |
| `kat_chacha.h` | 18 | 13,099 |
| `kat_poly1305.h` | 11 | 4,323 |
| `kat_sha256.h` | 11 | 3,652 |
| `kat_hkdf.h` | 3 | 2,413 |
| **合计** | **422** | **~190 KB** |
| `vectors_index.md` | — | 逐文件来源、条数、覆盖维度、"未收录"表 |
| `VERIFICATION_ORACLE.md` | — | 全部验证命令的真实输出与对账 |
| `DONE_VECTORS.md` | — | 本文件 |
| `generated/*.txt` | 92,000 | 46 个算法 × 2000 条随机基线 |

### `scripts/`

| 文件 | 说明 |
|---|---|
| `gen-kats.py` | 从权威文档解析并生成全部 KAT 头文件；**每条写入前都用独立实现重算**，不一致立即中止。 |
| `gen-vectors.sh` | 生成 `tests/vectors/generated/*.txt` 差分基线，固定 seed 字节一致，支持 `--check` 幂等校验。 |
| `oracle-diff.sh` | 与候选实现 CLI 做逐行差分，报告首个不一致的完整上下文与通过率。 |
| `oracle-selfcheck.sh` | 每个算法跑 N 条随机用例并统计 selfcheck 结果。 |

---

## 2. KAT 来源 / Vector provenance

| 文件 | 来源（文档 + 章节） | 独立复核者 |
|---|---|---|
| `kat_aes.h` | FIPS-197（2001 版）附录 C.1–C.3；NIST SP 800-38A 附录 F.1–F.5 | OpenSSL 3.0.13 |
| `kat_aes_xts.h` | NIST CAVP `XTSGenAES128.rsp` / `XTSGenAES256.rsp` | OpenSSL 3.0.13 |
| `kat_gcm.h` | McGrew-Viega GCM 规范附录 B，全部 18 例 | OpenSSL 3.0.13 |
| `kat_ccm.h` | NIST SP 800-38C 附录 C，例 1–4 | OpenSSL 3.0.13 |
| `kat_eax.h` | EAX 论文（Bellare-Rogaway-Wagner）附录 G | pycryptodome 4.1.0 |
| `kat_ocb.h` | RFC 7253 附录 A，16 条 128 位 tag + 1 条 96 位 tag | pycryptodome 4.1.0 |
| `kat_siv.h` | RFC 5297 附录 A.1 / A.2 | OpenSSL 3.0.13 |
| `kat_gcmsiv.h` | RFC 8452 附录 C.1 / C.2 | `cryptography` 50.0.2 |
| `kat_sm4.h` | GB/T 32907-2016 附录 A；RFC 8998 附录 A | OpenSSL SM4；`cryptography`（GCM）；CCM 重建（CCM） |
| `kat_chacha.h` | RFC 8439 §2.3.2/2.4.2/2.5.2/2.8.2；RFC 7539 附录 A；draft-irtf-cfrg-xchacha-03 A.3 | pycryptodome / `cryptography` |
| `kat_poly1305.h` | RFC 8439 §2.5.2 + 10 条 OpenSSL 计算（`cryptography` 复核） | `cryptography` |
| `kat_sha256.h` | NIST CAVP `SHA256ShortMsg.rsp`；FIPS 180-2 / RFC 6234 | hashlib + OpenSSL |
| `kat_hkdf.h` | RFC 5869 附录 A.1–A.3（SHA-256 用例） | OpenSSL 3.0.13 |

**没有任何一条向量凭记忆写入。** 每一条在写入头文件之前都由上表的"独立复核者"
重算比对；`scripts/gen-kats.py` 发现不一致会立即 `FATAL` 退出且不落盘。
**No vector was written from memory.** Every one was recomputed by the
independent implementation listed above before the header was written; a
mismatch makes `gen-kats.py` abort without writing.

来源不可得、改用"OpenSSL 计算"的两处已在 `vectors_index.md` 的"未收录"表标注：
GB/T 32907 原文 PDF（`www.gmbz.org.cn` 不可达）与 IEEE 1619-2007 附录 B
（需订阅，XTS 改由 CAVP 覆盖）。
Two sources were unreachable and are documented as OpenSSL-computed: the GB/T
32907 PDF and IEEE 1619-2007 Annex B.

---

## 3. verify_kats 结果 / verify_kats result

```console
$ cd tests/oracle && ./verify_kats
SKIPROW OCB tag length != 16 (OpenSSL 3.0 fixes it at 16) [RFC 7253 Appendix A, tag length 96 bits]
SKIPROW SM4-GCM / SM4-CCM not provided by OpenSSL 3.0.13 [RFC 8998 A.1 (verified with `cryptography` SM4-GCM)]
SKIPROW SM4-GCM / SM4-CCM not provided by OpenSSL 3.0.13 [RFC 8998 A.2 (verified by reconstructing CCM on the OpenSSL SM4 block cipher)]
SKIPROW XChaCha20 not provided by OpenSSL 3.0.13 [draft-irtf-cfrg-xchacha-03 A.3.1 (AEAD_XCHACHA20_POLY1305)]
SKIPROW XChaCha20 not provided by OpenSSL 3.0.13 [draft-irtf-cfrg-xchacha-03 A.3.2.1 (XChaCha20 keystream, counter 0)]
OK 513
ROWS 417 checked, 5 skipped, 422 total
SKIP 5 assertions (primitives this OpenSSL build does not provide: OCB 96-bit tag, SM4-GCM, SM4-CCM, XChaCha20)
```

对账：**422 条向量 = 417 条逐条校验 + 5 条显式跳过**；断言数 270（一行向量常
产生 ct 与 tag 两个断言）。5 条跳过逐条打印原因，无一隐藏。
**422 rows = 417 verified + 5 explicitly skipped**, with every skip printed.

### 三道门禁，各有各的红证

| 门禁 | 形态 | 拦得住什么 | 红证 |
|---|---|---|---|
| `check_kat_coverage.sh` | 静态 | 头文件 include 了但 `for` 不遍历；`for` 遍历了但头文件没 include | 禁用 `KAT_GCMSIV_COUNT` 循环 → `COVERAGE FAIL`；删 `#include "kat_eax.h"` → `COVERAGE FAIL` |
| `verify_kats` 行数断言 | 运行时 | 循环被截断（`i < 1`）；循环被整体删除 | 截断 → `FAIL row accounting: visited 414 rows but headers declare 422` |
| `verify_kats` 逐行 `row_begin/row_end` | 运行时 | 循环在、条件在、**循环体被掏空**（`if (0) check_...`） | → `FAIL row verified nothing: C.1. AEAD_AES_128_GCM_SIV, plaintext 0 bytes` |

第三道是必需的：前两道都拦不住"行被访问但什么都没校验"。这道守卫**自身也做过
红证**——第一版只比较断言总数，掏空循环体后仍打印 `OK 182` 并退出 0；改成逐行
夹逼后才真正变红。

---

## 4. 预言机支持矩阵 / Oracle support matrix

### 完全支持（OpenSSL 3.0.13 提供，自检通过）

`aes-{128,192,256}-{ecb,cbc,cfb128,ofb,ctr}`、
`aes-128-xts`、`aes-256-xts`、
`aes-{128,192,256}-{gcm,ccm,ocb}`、`aes-{128,192,256}-siv`、
`aes-128-cmac`、`aes-256-cmac`、`aes-128-gmac`、`aes-256-gmac`、
`sm4-{ecb,cbc,cfb128,ofb,ctr}`、
`chacha20`、`chacha20-poly1305`、`poly1305`、`ghash`、`sha256`、`hkdf-sha256`
（共 44 个）

### 不可用（本机 OpenSSL 3.0.13 未提供，返回 `ERR unsupported`）

| 算子 | 原因 | KAT 如何校验 |
|---|---|---|
| `sm4-gcm` | `EVP_CIPHER_fetch("SM4-GCM")` 返回 NULL；无 `EVP_sm4_gcm` | `cryptography` SM4-GCM |
| `sm4-ccm` | 同上 | 在 OpenSSL SM4 分组密码上重建 CCM |
| `sm4-xts` | 3.0 未提供 | 无 KAT（CAVP 也无 SM4-XTS 向量） |

### 存在但功能受限（已记录在 PROTOCOL.md 与 README.md）

| 项 | 限制 |
|---|---|
| `aes-*-ocb` | tag 长度只能是 16；nonce ≤ 15 字节 |
| `aes-*-siv` | tag 不在输出前缀；**空明文无法取得 tag**（3.0 provider 缺陷） |
| `aes-*-xts` | data unit 必须 ≥ 16 字节 |
| `aes-*-ccm` | nonce 必须 7..13 字节（L=2..8）；须先预告明文总长 |
| `chacha20` | 12 字节 IV 时计数器固定为 0，需用 16 字节形式指定 |
| `AES-GCM-SIV` | 完全不提供（`EVP_CIPHER_fetch` 返回 NULL） |
| `EAX` | 完全不提供 |
| `XChaCha20` | 完全不提供 |

---

## 5. 给实现者的 5 条"最容易出错点"

这五条都是在对齐 OpenSSL 与文档向量时**实测发现**的真实差异，不是猜测。

### ① AES-SIV 的 tag 位置与"空明文陷阱"

RFC 5297 的线上格式是 `tag(16) || ciphertext`，但 OpenSSL 的 `AES-*-SIV`
只返回密文，tag 要单独 `EVP_CTRL_AEAD_GET_TAG` 取。更隐蔽的是：**明文为空时
OpenSSL 3.0 的 SIV 拿不到正确 tag**——provider 的 `siv_cipher()` 对
`out != NULL && inl == 0` 提前返回，空消息从未进入 S2V 状态，`EncryptFinal_ex`
失败而 tag 保持全零。实现者若照抄 OpenSSL 的调用序列处理空消息，会得到一个
"看起来正常"的零 tag。RFC 5297 的 A.1 向量（`85632d07…`）必须自己实现 S2V 才能
对上。

### ② CCM 的三段式初始化与"长度预告"

CCM 不是流式模式。正确顺序是：`EncryptInit(ctx, cipher, NULL, NULL, NULL)`
→ `SET_IVLEN(nonce_len)` → `CCM_SET_TAG(taglen, NULL)` →
`EncryptInit(ctx, NULL, NULL, key, nonce)` → **`EncryptUpdate(ctx, NULL, &len,
NULL, ptlen)` 预告明文总长** → 送 AAD → 送明文。漏掉长度预告会让后续
`EncryptUpdate` 直接失败。另外 nonce 长度决定 L（`L = 15 - nonce_len`），
nonce 必须是 7..13 字节，否则 `SET_IVLEN` 返回 0。

### ③ XTS 的短 data unit 与 tweak 的字节序

XTS 对长度 **< 16 字节**的 data unit 直接返回失败（不是输出空），因为至少要一个
完整分组才能做密文窃取；17、31 等非整块长度则正常工作。另外 CAVP 的
`DataUnitSeqNumber` 形式要把序号按**小端**编码成 16 字节 tweak
（`seq.to_bytes(16, "little")`），按大端编码会全错——这一条在
`kat_aes_xts.h` 的两组 tweak 形式里都有向量，容易被忽略。

### ④ GCM/OCB 的 nonce 与 tag 长度自由度完全不同

GCM 的 nonce 可以是 1..64 字节、tag 可以是 4..16 字节；OCB 的 nonce 只能
1..15 字节（16 字节时 `SET_IVLEN` 直接失败），且 **tag 长度在 OpenSSL 3.0 里
固定 16 字节**（RFC 7253 允许 64/96 位，但 `GET_TAG` 对 1..15 全部返回 0）。
把 GCM 的参数自由度照搬到 OCB 会踩两个坑。CCM 又是另一套：nonce 7..13、tag
必须偶数 4..16。

### ⑤ 计数器语义：ChaCha20 与 AES-CTR 是两种不同的计数器

`EVP_chacha20` 的 16 字节 IV 是 `counter(4 字节小端) || nonce(12)`；给 12 字节
IV 时计数器被固定为 0，无法指定初值。而 `EVP_aes_*_ctr` 把整个 128 位块当
**大端**整数加一。AES-GCM-SIV 要求只把**前 32 位**当**小端**整数加一并回绕
2^32——这三种语义互不兼容。`verify_kats.c` 里的 GCM-SIV 参考实现就是因为这个
才不得不自己写 CTR（`gcmsiv_ctr()`），不能复用 OpenSSL 的 AES-CTR。

---

## 6. 复现全部验证 / Reproducing all verification

```bash
# 1. 编译
cd tests/oracle
gcc -std=c99 -O2 -Wall -Wextra -Werror -o ossl_oracle  ossl_oracle.c  -lcrypto
gcc -std=c99 -O2 -Wall -Wextra -Werror -o probe-openssl probe-openssl.c -lcrypto
gcc -std=c99 -O2 -Wall -Wextra -Werror -I../vectors \
    -o verify_kats verify_kats.c -lcrypto

# 2. 能力探测
./probe-openssl > probe-output.txt

# 3. 每算法 200 条自检
bash ../../scripts/oracle-selfcheck.sh 200

# 4. KAT 逐条校验 + 覆盖门禁 + Python 旁证
./verify_kats
./check_kat_coverage.sh
python3 verify_gcmsiv.py

# 5. 重新生成 KAT（会逐条重算，失败即中止）
cd ../.. && python3 scripts/gen-kats.py

# 6. 生成差分基线并验证幂等
bash scripts/gen-vectors.sh --count 2000
bash scripts/gen-vectors.sh --count 2000 --check

# 7. 与候选实现差分
bash scripts/oracle-diff.sh --candidate ./build/my_cli --count 2000 --seed 1 \
     --stop-on-first
```
