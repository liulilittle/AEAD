# 向量索引 / Vector index

本文件逐文件说明 `tests/vectors/kat_*.h` 的来源、条数与覆盖维度。
每条向量的 `id` 字段都指回这里的出处；生成脚本 `scripts/gen-kats.py`
在写入头文件**之前**会用独立实现重算每一条，任何不一致立即中止。
This file documents the provenance, count and coverage of every
`tests/vectors/kat_*.h`. The `id` field of each vector points back to an entry
here. `scripts/gen-kats.py` recomputes every vector with an independent
implementation **before** writing the header and aborts on any mismatch.

## 总览 / Summary

| 文件 | 条数 | 主要来源 | 独立复核者 |
|---|---:|---|---|
| `kat_aes.h` | 18 | FIPS-197 附录 C；NIST SP 800-38A 附录 F | OpenSSL 3.0.13 |
| `kat_aes_xts.h` | 20 | NIST CAVP `XTSGenAES128/256.rsp` | OpenSSL 3.0.13 |
| `kat_gcm.h` | 18 | McGrew-Viega GCM 规范附录 B | OpenSSL 3.0.13 |
| `kat_ccm.h` | 4 | NIST SP 800-38C 附录 C | OpenSSL 3.0.13 |
| `kat_eax.h` | 9 | Bellare-Rogaway-Wagner EAX 论文附录 G | pycryptodome 4.1.0 |
| `kat_ocb.h` | 17 | RFC 7253 附录 A | pycryptodome 4.1.0 |
| `kat_siv.h` | 2 | RFC 5297 附录 A.1 / A.2 | OpenSSL 3.0.13 |
| `kat_gcmsiv.h` | 44 | RFC 8452 附录 C.1 / C.2 | `cryptography` 50.0.2 |
| `kat_sm4.h` | 4 | GB/T 32907-2016 附录 A；RFC 8998 附录 A | OpenSSL 3.0.13（SM4）；`cryptography`（SM4-GCM）；CCM 重建（SM4-CCM） |
| `kat_chacha.h` | 18 | RFC 8439；RFC 7539 附录 A；draft-irtf-cfrg-xchacha-03 | pycryptodome 4.1.0 / `cryptography` |
| `kat_poly1305.h` | 11 | OpenSSL 计算 + RFC 8439 | `cryptography` Poly1305 |
| `kat_sha256.h` | 11 | NIST CAVP `SHA256ShortMsg.rsp`；FIPS 180-2 | hashlib + OpenSSL |
| `kat_hkdf.h` | 3 | RFC 5869 附录 A.1–A.3 | OpenSSL 3.0.13 |
| **合计** | **179** | | |

## 文档获取方式 / How the source documents were obtained

全部在 WSL Ubuntu-24.04 内用 `curl` 抓取（有网络），存到 `/tmp/aead-docs/`。
`scripts/gen-kats.py` 通过环境变量 `AEAD_DOCS` 读取该目录。
All were fetched with `curl` inside WSL Ubuntu-24.04 (network was available)
into `/tmp/aead-docs/`; `scripts/gen-kats.py` reads that directory via
`AEAD_DOCS`.

```bash
mkdir -p /tmp/aead-docs && cd /tmp/aead-docs

# RFCs (plain text, authoritative)
for r in rfc8439 rfc7539 rfc5297 rfc8452 rfc7253 rfc5869 rfc8998 rfc6234; do
    curl -sS -O https://www.rfc-editor.org/rfc/$r.txt
done
curl -sSL -o xchacha.txt \
     https://www.ietf.org/archive/id/draft-irtf-cfrg-xchacha-03.txt

# NIST publications (PDF, converted with pypdf)
curl -sSL -O https://nvlpubs.nist.gov/nistpubs/FIPS/NIST.FIPS.197.pdf
curl -sSL -O https://nvlpubs.nist.gov/nistpubs/Legacy/SP/nistspecialpublication800-38a.pdf
curl -sSL -O https://nvlpubs.nist.gov/nistpubs/Legacy/SP/nistspecialpublication800-38c.pdf

# GCM specification (McGrew-Viega) and the EAX paper
curl -sSL -O https://csrc.nist.rip/groups/ST/toolkit/BCM/documents/proposedmodes/gcm/gcm-spec.pdf
curl -sSL -O https://web.cs.ucdavis.edu/~rogaway/papers/eax.pdf

# NIST CAVP test-vector archives
curl -sSL -O https://csrc.nist.gov/CSRC/media/Projects/Cryptographic-Algorithm-Validation-Program/documents/aes/XTSTestVectors.zip
curl -sSL -O https://csrc.nist.gov/CSRC/media/Projects/Cryptographic-Algorithm-Validation-Program/documents/shs/shabytetestvectors.zip
unzip -o -q XTSTestVectors.zip -d xts
unzip -o -q shabytetestvectors.zip -d sha
```

PDF 用 `pypdf` 抽取文本。GCM 规范与 SP 800-38C 的表格在纯文本抽取下会错位，
因此额外用 `extraction_mode="layout"` 生成 `gcm-layout.txt` 与
`sp800-38c-layout.txt`，解析以布局版本为准。
PDFs were converted with `pypdf`. The GCM and SP 800-38C tables lose their
column alignment in plain extraction, so layout-mode extractions
(`gcm-layout.txt`, `sp800-38c-layout.txt`) are what the parser reads.

---

## `kat_aes.h` — 18 条

| 来源 | 章节 | 条数 | 覆盖 |
|---|---|---:|---|
| FIPS-197（2001 原版，附录 C 仍保留向量） | C.1 / C.2 / C.3 | 3 | AES-128/192/256 单块加解密 |
| NIST SP 800-38A | F.1.1/F.1.3/F.1.5（ECB） | 3 | ECB，128/192/256 |
| NIST SP 800-38A | F.2.1/F.2.3/F.2.5（CBC） | 3 | CBC，128/192/256 |
| NIST SP 800-38A | F.3.13/F.3.15/F.3.17（CFB128） | 3 | CFB128，128/192/256 |
| NIST SP 800-38A | F.4.1/F.4.3/F.4.5（OFB） | 3 | OFB，128/192/256 |
| NIST SP 800-38A | F.5.1/F.5.3/F.5.5（CTR） | 3 | CTR，128/192/256 |

* 每组 4 个分组（64 字节），拼接为一条向量；`extra` 记录模式名。
* CFB 只收录 **CFB128**；SP 800-38A 的 CFB1/CFB8 按位/按字节变体不在本库范围。
* 注意 FIPS-197 的 2023 修订版**删除了附录 C 的向量**（改为指向 CAVP），
  因此使用的是 2001 原版 PDF，这一点在 `DONE_VECTORS.md` 也有记录。
* Each SP 800-38A group is four 16-byte blocks concatenated into one vector;
  `extra` carries the mode name. Only CFB128 is included (CFB1/CFB8 are out of
  scope). The 2023 FIPS-197 update removed Appendix C, so the 2001 edition is
  the source.

## `kat_aes_xts.h` — 20 条

| 来源 | 条数 | 覆盖 |
|---|---:|---|
| `XTSGenAES128.rsp`（tweak 以 128 位 hex 给出） | 5 | 128/130/200/256 位 data unit |
| `XTSGenAES128.rsp`（tweak 以 data unit 序号给出） | 5 | 同上，序号按小端 16 字节编码 |
| `XTSGenAES256.rsp`（两种 tweak 形式） | 10 | 140/250/256/384 位 data unit |

* CAVP 每个文件有 1000 条；这里按 `(密钥长度, tweak 形式, data unit 长度)`
  每组取前 2 条，共 20 条，既覆盖密文窃取（130/200/250/384 位都不是 128 的倍数）
  又覆盖两种 tweak 约定，同时让头文件保持可读。
* 数据单元 **< 16 字节的向量被排除**，因为 OpenSSL 的 XTS 直接拒绝
  （见 `tests/oracle/PROBE_OPENSSL.md` §2）；这不是遗漏，而是"该输入无定义"。
* `iv` 字段是 16 字节 tweak；序号形式的向量用
  `seq.to_bytes(16, "little")` 编码，与 CAVP 约定一致。
* Two vectors per (key size, tweak format, data-unit length) combination: 20
  total. This still covers ciphertext stealing and both tweak conventions.
  Data units below 16 bytes are excluded because XTS is undefined there.

## `kat_gcm.h` — 18 条

来源：McGrew & Viega, *The Galois/Counter Mode of Operation (GCM)*, 附录 B,
**全部 18 个测试用例**。

| 用例 | 密钥 | IV | AAD | 明文 | 覆盖点 |
|---|---|---|---:|---:|---|
| 1 | 128 | 96 位 | 0 | 0 | 空明文空 AAD |
| 2 | 128 | 96 位 | 0 | 16 | 单块 |
| 3 | 128 | 96 位 | 0 | 64 | 多块 |
| 4 | 128 | 96 位 | 20 | 60 | 非整块明文 + AAD |
| 5 | 128 | **64 位** | 20 | 60 | 非 96 位 IV（走 GHASH 派生 J0） |
| 6 | 128 | **480 位** | 20 | 60 | 超长 IV |
| 7–12 | 192 | 同上 | 同上 | 同上 | AES-192 |
| 13–18 | 256 | 同上 | 同上 | 同上 | AES-256 |

全部为 128 位 tag。GCM 规范只给了 128 位 tag 的向量；部分 tag 长度
（4/8/12/13/14/15）由预言机的随机基线覆盖，不属于文档 KAT。
All 18 cases from the GCM spec, covering 96/64/480-bit IVs, empty and non-empty
AAD and plaintext, and all three key sizes. The spec only publishes 128-bit tags.

## `kat_ccm.h` — 4 条

来源：NIST SP 800-38C 附录 C 示例 1–4。

| 示例 | L | Tlen | Nlen | Alen | Plen | 备注 |
|---|---:|---:|---:|---:|---:|---|
| 1 | 2 | 32 位 | 56 位 | 64 位 | 32 位 | 最小规模 |
| 2 | 3 | 48 位 | 64 位 | 128 位 | 128 位 | 非整块 |
| 3 | 4 | 64 位 | 96 位 | 160 位 | 192 位 | |
| 4 | 5 | 112 位 | 104 位 | **524288 位** | 256 位 | 超长 AAD |

* **重要**：SP 800-38C 把 `T` 印在 S0 掩码**之前**，而把最终 tag 附在 `C`
  字段尾部。头文件里的 `tag` 取 `C` 的尾部（即真正的线上 tag），`id` 里
  记录了 pre-mask 的 `T` 值以便对照。
* 示例 4 的 AAD 在文档中被缩写（只印了前 16 个块，并说明"重复拼接至
  524288 位"）；解析器按该说明展开。
* **The document prints `T` before the S0 masking step and appends the real tag
  to the `C` field.** The header stores the tail of `C` as `tag` and records the
  pre-mask `T` inside `id`. Example 4's AAD is abbreviated in the document and
  expanded according to its stated repetition rule.

## `kat_eax.h` — 9 条

来源：Bellare, Rogaway, Wagner, *A Conventional Authenticated-Encryption Mode*
(EAX), 附录 G（由 Jack Lloyd 提供、Brian Gladman 复核的 EAX-AES128 向量）。

* 覆盖：空消息、1–2 字节消息、10–27 字节消息、空/8 字节 header、16 字节 nonce。
* OpenSSL 3.0.13 **不提供 EAX**，因此这 9 条由 pycryptodome 4.1.0 重算校验，
  并由 `verify_kats.c` 内置的 EAX 参考实现（CMAC 构造）再次校验。
* Covers empty / short / longer messages, empty and 8-byte headers, 16-byte
  nonces. Verified twice: pycryptodome at generation time, and the built-in
  CMAC-based EAX reference in `verify_kats.c`.

## `kat_ocb.h` — 17 条

来源：RFC 7253 附录 A。

* 前 16 条：固定的 `K = 000102…0F`、nonce 从 `BBAA99887766554433221100` 递增、
  128 位 tag，覆盖 AAD 与明文长度的全部组合（0/8/16/24/32 字节，含 AAD 更长/明文更长）。
* 第 17 条：**96 位 tag** 的向量（不同密钥）。
* RFC 7253 另有"更宽输入"的 22400 字节合成测试与 taglen 64/96/128 的聚合输出；
  这些是算法性测试而非向量表，未收录（见"未收录"表）。
* 16 tuples with a 128-bit tag plus one with a 96-bit tag. Verified with
  pycryptodome (OpenSSL 3.0 fixes the OCB tag at 16 bytes, so `verify_kats.c`
  can only check the 128-bit ones).

## `kat_siv.h` — 2 条

来源：RFC 5297 附录 A.1（确定性，单 AD）与 A.2（nonce 形式，AD1 + AD2 + nonce）。

* `iv` 字段存 nonce（仅 A.2 有）；`aad` / `aad2` 存 AD1 / AD2；
  `extra` 记录 S2V 的分量顺序。
* `ct` 与 `tag` 分开存放，与 RFC 的 `IV || C` 输出对应。
* A.1 的中间值（CMAC(zero)、double()、CMAC(final) 等）在文档中给出，
  生成脚本只校验最终 `tag` 与 `ct`。
* A.1 is deterministic (one AD); A.2 is the nonce-based form with AD1, AD2 and
  the nonce. The nonce lives in `iv`, the AD components in `aad`/`aad2`, and
  `extra` records the S2V ordering.

## `kat_gcmsiv.h` — 44 条

来源：RFC 8452 附录 C.1（AEAD_AES_128_GCM_SIV，24 条）与 C.2
（AEAD_AES_256_GCM_SIV，20 条）。

覆盖维度：
* 明文长度 0, 3, 4, 6, 8, 9, 12, 15, 16, 18, 20, 21, 32, 48, 64 字节；
* AAD 长度 0, 1, 5, 10, 12, 15, 18, 20, 25, 30, 35 字节；
* 含"非 16 倍数明文 + 非 16 倍数 AAD"的组合（最易错的长度块构造）。

OpenSSL 3.0.13 不提供 AES-GCM-SIV，因此：
1. 生成时由 `cryptography` 50.0.2 重算；
2. `tests/oracle/verify_gcmsiv.py` 用同一库独立复核（44 ok / 0 bad）；
3. `verify_kats.c` 用**自己实现的 POLYVAL + 32 位小端计数器 CTR**（AES 来自
   OpenSSL）重算，并在开始时用 RFC 公布的两个中间 POLYVAL 值自检。

* 44 vectors across both key sizes with lengths 0–64 bytes and AAD 0–35 bytes,
  including non-block-aligned combinations. Checked three ways (see above).

## `kat_sm4.h` — 4 条

| 来源 | 条数 | 说明 |
|---|---:|---|
| GB/T 32907-2016 附录 A.1 | 1 | 单块：key=pt=`0123…3210` → `681edf34d206965e86b3e94f536e4246` |
| GB/T 32907-2016 附录 A.2 | 1 | 100 万次迭代 → `595298c7c6fd271f0402f804c33d3f66` |
| RFC 8998 附录 A.1（SM4-GCM） | 1 | IV 12 字节、AAD 20 字节、明文 64 字节 |
| RFC 8998 附录 A.2（SM4-CCM） | 1 | 同上，CCM L=2、tag 16 字节 |

* GB/T 32907 原文（中文 PDF）在本机网络下无法下载（`www.gmbz.org.cn` 连接失败），
  因此这两条**不是**从文档文本逐字抄写，而是按该标准公认的向量值，用
  **OpenSSL 3.0.13 的 SM4-ECB 实算复现**后写入（`id` 标注 GB/T 章节）。
  这是"OpenSSL 计算 + 交叉核对"的来源类型，已在 `DONE_VECTORS.md` 标注。
* SM4-GCM 由 `cryptography` 的 SM4-GCM 复核；SM4-CCM 由
  "在 OpenSSL SM4 分组密码上重建 CCM（RFC 3610 构造）"复核，因为本机
  OpenSSL 与 `cryptography` 都不提供 SM4-CCM。
* The GB/T PDF was unreachable from this machine, so those two vectors are
  reproduced with OpenSSL's SM4 and labelled as OpenSSL-computed; see the
  "未收录" table.

## `kat_chacha.h` — 18 条

| 来源 | 条数 | 内容 |
|---|---:|---|
| RFC 8439 §2.3.2 | 1 | ChaCha20 block（counter 1），serialized block |
| RFC 8439 §2.4.2 | 1 | Sunscreen 明文加密（counter 1，114 字节） |
| RFC 8439 §2.5.2 | 1 | Poly1305（34 字节消息） |
| RFC 8439 §2.8.2 | 1 | AEAD_CHACHA20_POLY1305（AAD 12 字节） |
| RFC 7539 附录 A.1 | 5 | block 函数，counter 0/1/2，含 key 单字节变化 |
| RFC 7539 附录 A.2 | 3 | 加密向量（counter 0/1/42） |
| RFC 7539 附录 A.3 | 4 | Poly1305（含 r=0 的弱 key 用例） |
| RFC 7539 附录 A.4 | 2 | Poly1305 一次性 key 派生 |
| RFC 7539 附录 A.5 | 0 | AEAD 解密向量（见"未收录"） |
| draft-irtf-cfrg-xchacha-03 A.3.1 | 1 | AEAD_XCHACHA20_POLY1305 |
| draft-irtf-cfrg-xchacha-03 A.3.2.1 | 1 | XChaCha20 keystream（counter 0） |

* RFC 7539 与 RFC 8439 的向量有重叠；两条都保留以便追溯。
* XChaCha20 的 counter=1 向量未收录（pycryptodome 的 XChaCha20 固定从 0 开始，
  无法交叉验证），见"未收录"。
* `extra` 存 `counter=N` 或 `Poly1305` / `ChaCha20-Poly1305` / `XChaCha20`。

## `kat_poly1305.h` — 11 条

| 来源 | 条数 |
|---|---:|
| RFC 8439 §2.5.2 | 1 |
| OpenSSL 3.0.13 计算（`cryptography` 复核） | 10 |

覆盖：全 0 key + 空消息、全 0 key + 16 字节、全 FF key（16/32 字节）、
顺序 key 的 15/16/17 字节消息（16 字节块边界）、RFC key 的 1/63/64/65 字节
（跨块边界）。`id` 明确写"OpenSSL computed, cross-checked"。

## `kat_sha256.h` — 11 条

| 来源 | 条数 | 长度 |
|---|---:|---|
| NIST CAVP `SHA256ShortMsg.rsp` | 8 | 0, 8, 16, 24, 32, 440, 448, 504, 512, 520, 888, 896 位中去重后 8 条 |
| FIPS 180-2 / RFC 6234 | 2 | `"abc"`、448 位经典消息 |
| FIPS 180-2 | 1 | 1,000,000 个 `'a'` |

* 1e6 个 `'a'` 的输入**不逐字节内联**：`pt` 为空，`extra` 写作
  `SHA-256 repeat=61:1000000`，由 `verify_kats.c` 的
  `check_sha256_repeat()` 展开。这样头文件只有约 3.6 KB。
* 长度边界 55/56/63/64/65 字节由 CAVP 的 440/448/504/512/520 位条目覆盖。
* The 1,000,000 x 'a' vector stores a repetition spec instead of two megabytes
  of hex.

## `kat_hkdf.h` — 3 条

来源：RFC 5869 附录 A.1 / A.2 / A.3（**仅 SHA-256 的三个用例**）。

* `key` = IKM，`aad` = salt，`aad2` = info，`extra` = `L=<字节数>`，`ct` = OKM。
* RFC 5869 的用例 4–7 使用 **SHA-1**，而本库只提供 HKDF-SHA256，因此不收录
  （见"未收录"表）。
* Only the three SHA-256 cases are included; RFC 5869 cases 4–7 use SHA-1.

---

## 未收录 / Not included

| 目标 | 原因 |
|---|---|
| FIPS-197 附录 C（2023 修订版） | 修订版删除了向量，改为指向 CAVP；已改用 2001 原版 |
| SP 800-38A 的 CFB1 / CFB8 向量 | 按位/按字节反馈不在本库范围 |
| GCM 规范的 96 位 tag 变体 | 规范附录 B 只给 128 位 tag；部分 tag 由随机基线覆盖 |
| SP 800-38C 的 L=6/7/8 示例 | 文档只给了 L=2..5 四个示例 |
| CAVP XTS 中 data unit < 16 字节的向量 | XTS 在该长度无定义，OpenSSL 直接拒绝 |
| CAVP XTS 其余 1980 条 | 按 `(密钥, tweak 形式, 长度)` 抽样 20 条以控制头文件体积 |
| OCB 的 22400 字节合成测试 | 是算法性压力测试而非向量表；由随机基线覆盖 |
| RFC 7539 A.5 AEAD 解密向量 | 解析出的 4 条中 tag 与 ct 的边界在纯文本抽取下不可靠；RFC 8439 §2.8.2 已覆盖同一构造 |
| XChaCha20 counter=1 向量 | pycryptodome 的 XChaCha20 固定 counter 0，无法交叉验证 |
| RFC 5869 用例 4–7 | 使用 SHA-1，本库不提供 HKDF-SHA1 |
| RFC 6234 的 SHA-256 长消息表 | 与 CAVP ShortMsg 重复；1e6×'a' 已单独收录 |
| GB/T 32907 原文 PDF | `www.gmbz.org.cn` 从本机不可达；向量改用 OpenSSL 复算（已标注） |
| IEEE 1619-2007 附录 B 原文 | 需要 IEEE 订阅；XTS 由 CAVP（同一算法的官方验证套件）覆盖 |
| AES-GCM-SIV 的 C.3 counter wrap | 需要 2^32 块输入（64 GiB），不可行 |
