# OpenSSL differential oracle / OpenSSL 差分预言机

`tests/oracle/` 存放**只用于测试**的工具：一个链接 `libcrypto` 的预言机程序、
一个能力探测程序、KAT 校验程序和覆盖门禁。最终密码库**不依赖** OpenSSL。
This directory holds **test-only** tooling: an oracle linked against `libcrypto`,
a capability probe, a KAT verifier and a coverage gate. The library itself does
**not** depend on OpenSSL.

---

## 文件 / Files

| 文件 | 作用 |
|---|---|
| `ossl_oracle.c` | 差分预言机 CLI（46 个算子，逐行协议，强制回环自检） |
| `PROTOCOL.md` | 协议的规范定义（中英双语） |
| `probe-openssl.c` | 探测本机 OpenSSL 提供哪些算法、以及关键边界行为 |
| `probe-output.txt` | 上述探测在本机（OpenSSL 3.0.13 / Ubuntu 24.04）的真实输出 |
| `PROBE_OPENSSL.md` | 探测结论摘要（含"不可用项"清单） |
| `verify_kats.c` | 逐条重算 `tests/vectors/kat_*.h`，输出 `OK <n>` |
| `check_kat_coverage.sh` | 机械门禁：每个 `kat_*.h` 的 `*_COUNT` 必须真的被遍历 |
| `verify_gcmsiv.py` | 用 Python `cryptography` 独立复核 GCM-SIV 向量（可选旁证） |
| `README.md` | 本文件 |

---

## 编译 / Build

```bash
cd tests/oracle
gcc -std=c99 -O2 -Wall -Wextra -Werror -o ossl_oracle  ossl_oracle.c  -lcrypto
gcc -std=c99 -O2 -Wall -Wextra -Werror -o probe-openssl probe-openssl.c -lcrypto
gcc -std=c99 -O2 -Wall -Wextra -Werror -I../vectors \
    -o verify_kats verify_kats.c -lcrypto
```

`-Werror` 是硬要求：三个程序在本机全部零告警通过（见
`tests/vectors/VERIFICATION_ORACLE.md`）。
`-Werror` is mandatory; all three compile warning-free (see
`tests/vectors/VERIFICATION_ORACLE.md`).

---

## 用预言机做差分 / Diffing a candidate implementation

候选实现只需要实现**同样的逐行协议**（见 `PROTOCOL.md`），然后用
`scripts/oracle-diff.sh`：

```bash
# 2000 random cases for one algorithm, stop at the first mismatch
scripts/oracle-diff.sh --algo aes-128-gcm --count 2000 --seed 1 --stop-on-first \
    --candidate ./build/my_aead_cli

# every algorithm, 500 cases each
scripts/oracle-diff.sh --count 500 --seed 7 --candidate ./build/my_aead_cli
```

脚本会先让 `ossl_oracle --emit-requests` 生成确定性的请求流，再同时喂给两侧，
逐行比对。首个不一致会打印完整的算法、key、iv、aad、pt 与两侧输出。
The script generates a deterministic request stream with
`ossl_oracle --emit-requests`, feeds both sides and compares line by line. The
first mismatch prints the full algorithm, key, iv, aad, pt and both outputs.

手工单条查询 / one-off query:

```bash
printf '%s\n' 'aes-128-ecb key=000102030405060708090a0b0c0d0e0f in=00112233445566778899aabbccddeeff' \
  | ./ossl_oracle
# OK 69c4e0d86a7b0430d8cdb78070b4c55a
```

---

## 生成大规模基线 / Generating large baselines

```bash
scripts/gen-vectors.sh              # 默认每个算法 2000 条
scripts/gen-vectors.sh --count 500  # 自定义条数
```

输出落在 `tests/vectors/generated/*.txt`，格式为
`REQ <请求>` + `<响应>` 交替，固定 seed 下**字节完全一致**（幂等）。
Output lands in `tests/vectors/generated/*.txt` as alternating
`REQ <request>` / `<response>` lines and is byte-identical for a fixed seed.

---

## 校验 KAT / Verifying the KATs

```bash
cd tests/oracle
./verify_kats          # 期望：OK 513 / ROWS 417 checked, 5 skipped, 422 total
./check_kat_coverage.sh
```

`verify_kats` 对 OpenSSL 3.0.13 **不提供**的原语采用两种方式之一：
For primitives OpenSSL 3.0.13 does **not** provide, `verify_kats` uses one of:

1. **内置独立参考实现**（用 OpenSSL 提供的可信原语 + 按规范自己写组合逻辑）：
   * **EAX**：`OMAC_K^t(X) = CMAC(K, [t]_128 || X)`，用 `EVP_MAC` 的 CMAC 与
     AES-CTR 组合。组合逻辑抄自 EAX 论文，不是抄 KAT 文件。
   * **AES-GCM-SIV**：`POLYVAL`（GF(2^128) 乘法，小端位序）+ RFC 8452 §4 的
     key schedule + 自实现的 32 位小端计数器 CTR（OpenSSL 的 AES-CTR 是
     128 位大端计数器，语义不同，不能直接用）。AES 本身仍来自 OpenSSL。
     程序启动时先用 RFC 8452 公布的两个中间 POLYVAL 值自检。
2. **标记跳过**并在输出里逐条列出（`SKIPROW`）：OCB 96 位 tag、SM4-GCM、
   SM4-CCM、XChaCha20。这些向量的正确性由 `scripts/gen-kats.py` 用
   `cryptography` / `pycryptodome` / 在 SM4 分组密码上重建的 CCM 校验。

1. **Built-in independent reference** (trusted OpenSSL primitives + composition
   logic written from the spec, not from the KAT file): EAX (CMAC-based OMAC)
   and AES-GCM-SIV (own POLYVAL and 32-bit LE counter CTR, since OpenSSL's
   AES-CTR counts the whole block big-endian). Both are self-tested against the
   RFC's published intermediate values before the KAT sweep.
2. **Explicit skip**, listed one by one as `SKIPROW`: OCB 96-bit tag, SM4-GCM,
   SM4-CCM, XChaCha20. `scripts/gen-kats.py` verifies those with
   `cryptography` / `pycryptodome` / a CCM reconstruction over SM4.

---

## 新增算法 / Adding an algorithm

1. 在 `ossl_oracle.c` 的 `algos[]` 表里加一行（`op`、`fetch` 名、kind、
   key/iv/blocksize/tag 长度）。
   Add a row to `algos[]` in `ossl_oracle.c`.
2. 若它不属于已有 `kind_t`，加一个 `do_*` 驱动并在 `execute()` 里分派。
   If it needs a new `kind_t`, add a `do_*` driver and dispatch it in
   `execute()`.
3. **必须**实现回环自检（可逆算法）或内部一致性校验（如 `ghash` 的重加密比对）。
   Implement the round-trip self-check (reversible) or an internal consistency
   check (like `ghash`).
4. 在 `gen_case()` 里补随机参数生成（长度、tag 长度、nonce 长度）。
   Extend `gen_case()` with the random parameter choices.
5. 更新 `PROTOCOL.md` 的算法表，并跑 `scripts/gen-vectors.sh` 生成基线。
   Update the table in `PROTOCOL.md` and regenerate the baselines.
6. 若新算法有 KAT，加入 `tests/vectors/kat_*.h` 并在 `verify_kats.c` 里遍历——
   `check_kat_coverage.sh` 会强制这一点。
   If it has KATs, add the header and iterate it in `verify_kats.c`;
   `check_kat_coverage.sh` enforces this.

---

## 已知的 OpenSSL 语义差异 / Known OpenSSL semantic traps

这些都是实测结论（证据见 `probe-output.txt` 与 `PROBE_OPENSSL.md`），
也是实现者最容易踩的坑。
All measured on this machine; evidence in `probe-output.txt`.

### 1. SIV 的 tag 不在输出前缀 / SIV does not prepend the tag

RFC 5297 的线上格式是 `tag || ciphertext`，但 OpenSSL 的 `AES-*-SIV` 只返回
密文，tag 要通过 `EVP_CTRL_AEAD_GET_TAG` 单独取，解密时再用
`EVP_CTRL_AEAD_SET_TAG` 送回去。直接按 RFC 拼 `tag||ct` 喂给 OpenSSL 会
`DecryptUpdate` 返回 0。
RFC 5297's wire format is `tag || ciphertext`, but OpenSSL returns only the
ciphertext; the tag comes from `EVP_CTRL_AEAD_GET_TAG` and must be supplied with
`EVP_CTRL_AEAD_SET_TAG`. Feeding `tag||ct` to OpenSSL fails.

### 2. SIV 空明文在 OpenSSL 3.0 上无法取到 tag / SIV empty plaintext is broken

provider 的 `siv_cipher()` 对 `out != NULL && inl == 0` 提前返回，不把空消息
登记到 S2V 状态，于是 `EncryptFinal_ex` 失败、tag 保持全零。本预言机因此对
空明文直接返回 `ERR unsupported`，而不是给出一个错误的零 tag。
The provider returns early for `out != NULL && inl == 0`, so the empty message
never reaches the S2V state: `EncryptFinal_ex` fails and the tag stays zero. The
oracle refuses instead of emitting a bogus zero tag.

### 3. XTS 拒绝短于 16 字节的 data unit / XTS rejects short data units

`len = 0..15` 时 `EVP_EncryptUpdate` 返回 0（不是"输出空"），因为 XTS 需要至少
一个完整分组才能做密文窃取。长度 ≥ 16 的非整块（如 17、31 字节）则正常工作。
For len 0..15 `EVP_EncryptUpdate` returns 0 (it is not "empty output"): XTS
needs at least one full block before ciphertext stealing can apply. Lengths
≥ 16 that are not block aligned (17, 31, …) work fine.

### 4. OCB 的 tag 长度固定 16 / OCB tag length is fixed at 16

RFC 7253 允许 64/96/128 位 tag，但 OpenSSL 3.0 的 OCB 只接受 16 字节；
1..15 全部 `GET_TAG` 返回 0。96 位 tag 的 KAT 因此只能由 pycryptodome 校验。
RFC 7253 allows 64/96/128-bit tags, but OpenSSL 3.0's OCB accepts only 16
bytes; every length 1..15 fails `GET_TAG`.

### 5. CCM 的参数顺序与长度预告 / CCM parameter order and length announcement

CCM 必须先 `SET_IVLEN`、再 `SET_TAG`、再带 key/nonce `Init`，然后**在送入任何
数据之前**用一次 `Update(ctx, NULL, &len, NULL, ptlen)` 预告明文总长；否则
`EncryptUpdate` 会失败。`EVP_CTRL_CCM_SET_TAG` 在加密时传 `NULL`（表示"我要
这么长的 tag"），解密时传真正的 tag 指针。
CCM needs `SET_IVLEN`, then `SET_TAG`, then `Init` with key/nonce, then a
length announcement `Update(ctx, NULL, &len, NULL, ptlen)` before any data.
`EVP_CTRL_CCM_SET_TAG` takes `NULL` when encrypting and the real tag when
decrypting.

### 6. ChaCha20 的 IV 长度有两种含义 / ChaCha20 IV length is overloaded

`EVP_chacha20` 接受 16 字节 IV = `counter(4, LE) || nonce(12)`，也接受 12 字节
IV（此时计数器固定为 0，无法指定）。要做 RFC 8439 的"任意初始计数器"必须
自己拼 16 字节 IV。`chacha20-poly1305` 只接受 12 字节 nonce，传 8 字节会
`invalid iv length`。
`EVP_chacha20` takes a 16-byte IV (`counter(4 LE) || nonce(12)`) or a 12-byte
IV (counter fixed at 0). Arbitrary RFC 8439 initial counters require assembling
the 16-byte form. `chacha20-poly1305` accepts only 12-byte nonces.

### 7. 本机不提供 SM4-GCM / SM4-CCM / SM4-XTS / AES-GCM-SIV / EAX

`EVP_CIPHER_fetch` 对这四个名字返回 NULL；`EVP_sm4_gcm` / `EVP_sm4_ccm` /
`EVP_aes_128_siv` / `EVP_aes_128_gcm_siv` 在 3.0 头文件里根本不存在（SIV 只能用
`EVP_CIPHER_fetch("AES-128-SIV")`）。预言机对这些返回
`ERR unsupported`，而不是假装成功。
`EVP_CIPHER_fetch` returns NULL for those names, and the legacy accessors do
not exist in the 3.0 headers. The oracle reports `ERR unsupported`.

### 8. AES-CTR 的计数器是整块大端 / AES-CTR counts the whole block big-endian

`EVP_aes_128_ctr` 把 128 位块整体当大端整数加一。AES-GCM-SIV 要求只把**前 32
位**当小端整数加一并回绕，两者不兼容——这也是 `verify_kats.c` 里 GCM-SIV 必须
自己写 CTR 的原因。
`EVP_aes_128_ctr` increments the whole 128-bit block as a big-endian integer,
whereas AES-GCM-SIV increments only the first 32 bits as a little-endian
integer. That is why `verify_kats.c` implements its own CTR for GCM-SIV.
