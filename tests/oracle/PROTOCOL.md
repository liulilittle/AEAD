# ossl_oracle 文本协议 / Text protocol

`tests/oracle/ossl_oracle` 是一个**仅供测试使用**的 OpenSSL 差分预言机。它逐行读取请求，
每行输出一行结果，用于把候选实现与 OpenSSL 3.0.13 做大规模逐字节差分。
`ossl_oracle` is a **test-only** differential oracle. It reads one request per
line and writes one result line per request, so a candidate implementation can
be diffed against OpenSSL 3.0.13 byte for byte at scale.

本文件是协议的唯一规范。`ossl_oracle.c`、`scripts/oracle-diff.sh`、
`scripts/gen-vectors.sh` 都以本文件为准。
This file is the normative protocol definition. `ossl_oracle.c`,
`scripts/oracle-diff.sh` and `scripts/gen-vectors.sh` all follow it.

---

## 1. 请求行 / Request line

```
<op> [key=<hex>] [iv=<hex>] [aad=<hex>]... [in=<hex>] [tag=<hex>]
     [taglen=<dec>] [len=<dec>] [counter=<dec>] [dir=enc|dec]
```

* 字段以**一个或多个空格或制表符**分隔；顺序不限，但 `op` 必须最先出现。
  Fields are separated by one or more spaces/tabs. Order is free, but `op`
  must come first.
* 每个字段形如 `name=value`，`name` 区分大小写。
  Every field is `name=value`; `name` is case sensitive.
* 空值写作单个 `-`（半角连字符）。例如 `aad=-` 表示空 AAD。
  An empty value is a single `-` (hyphen). `aad=-` means empty AAD.
* 以 `#` 开头的行与空行被忽略（可作为注释）。
  Lines starting with `#` and blank lines are ignored (usable as comments).
* 行首可带 `REQ ` 前缀，解析时会剥离；`--emit-requests` 输出即为此形式，
  便于把"请求 + 响应"直接串成一份可回放记录。
  A leading `REQ ` prefix is stripped; `--emit-requests` emits it so that a
  request/response pair can be replayed as one file.
* 十六进制必须是小写或大写均可、长度为偶数、不含 `0x` 前缀。
  Hex may be upper or lower case, must have an even number of digits and no
  `0x` prefix.

### 字段语义 / Field semantics

| 字段 field | 含义 meaning |
|---|---|
| `key` | 密钥。长度由算法固定（见 §3）。AES-SIV 为 2 倍长度。 / Key; length fixed per algorithm (§3). AES-SIV uses twice the AES key length. |
| `iv` | IV / nonce / XTS tweak。`aes-*-ecb` 与 `aes-*-siv` 必须省略或写 `-`。 / IV, nonce or XTS tweak. Omitted or `-` for ECB and SIV. |
| `aad` | 关联数据。**可重复**，最多 8 次。除 SIV 外只有第一个 `aad` 生效；SIV 把每个 `aad` 当作独立的 AD 分量，顺序即出现顺序。 / Associated data. **Repeatable**, up to 8 times. Only the first is used by every mode except SIV; SIV treats each occurrence as a separate AD component in order. |
| `in` | 明文（`dir=enc`）或密文（`dir=dec`）。 / Plaintext for `dir=enc`, ciphertext for `dir=dec`. |
| `tag` | 仅 `dir=dec` 使用；AEAD 标签。 / Used only with `dir=dec`; the AEAD tag. |
| `taglen` | AEAD 标签字节数。缺省取算法默认值（GCM/CCM/OCB/SIV/ChaCha20-Poly1305 为 16）。 / AEAD tag length in bytes; defaults to the algorithm default (16 for GCM/CCM/OCB/SIV/ChaCha20-Poly1305). |
| `len` | 仅 `hkdf-sha256`：输出字节数（1..65536）。 / Only for `hkdf-sha256`: output length in bytes (1..65536). |
| `counter` | 仅 `chacha20` 且 `iv` 为 12 字节时：32 位初始块计数器（十进制）。 / Only for `chacha20` with a 12-byte `iv`: the 32-bit initial block counter (decimal). |
| `dir` | `enc`（默认）或 `dec`。 / `enc` (default) or `dec`. |

---

## 2. 响应行 / Response line

只有三种形态，**永远是单行**：
Exactly three shapes, **always one line**:

```
OK <hex>                     未认证的可逆/单向运算
OK ct=<hex> tag=<hex>        AEAD 加密
OK pt=<hex>                  AEAD 解密
ERR <code> <message>         任何失败
```

* 空结果写作 `-`（例如空明文的 GCM 加密输出 `OK ct=- tag=...`）。
  An empty result is written `-` (e.g. `OK ct=- tag=...` for empty plaintext).
* `ERR` 的 `code` 是稳定的机器可读分类，`message` 可能变化。
  The `ERR` code is a stable machine-readable class; the message may change.

### 错误码 / Error codes

| code | 含义 meaning |
|---|---|
| `badreq` | 请求本身非法（未知 op、长度不对、tag 长度越界、非 hex 等）。 / Malformed request: unknown op, wrong length, tag length out of range, bad hex, … |
| `unsupported` | 该 OpenSSL 构建不提供此算法或此参数组合。**不是实现错误**，差分工具应记录并跳过。 / This OpenSSL build lacks the algorithm or parameter combination. **Not an implementation bug**; diff tools record and skip it. |
| `auth` | AEAD 解密认证失败（tag 不匹配）。 / AEAD decryption failed authentication (tag mismatch). |
| `selfcheck` | 预言机内部回环自检失败。**这是预言机自身的 bug**，必须当成硬错误。 / The oracle's internal round-trip self-check failed. This is an oracle bug and must be treated as fatal. |
| `crypto` | OpenSSL 返回了其它错误（附带 OpenSSL 的原因串）。 / Some other OpenSSL failure, with OpenSSL's reason string appended. |

---

## 3. 算法清单与参数约束 / Algorithm list and parameter constraints

`ossl_oracle --list` 输出全部 46 个算子名。长度单位均为**字节**。
`ossl_oracle --list` prints all 46 operator names. All lengths are in bytes.

### AES 分组/流模式 / AES block and stream modes

| op | key | iv | in |
|---|---|---|---|
| `aes-{128,192,256}-ecb` | 16/24/32 | 必须为 `-` | 16 的倍数 |
| `aes-{128,192,256}-cbc` | 16/24/32 | 16 | 16 的倍数 |
| `aes-{128,192,256}-cfb128` | 16/24/32 | 16 | 任意 |
| `aes-{128,192,256}-ofb` | 16/24/32 | 16 | 任意 |
| `aes-{128,192,256}-ctr` | 16/24/32 | 16 | 任意 |

**不加填充**：ECB/CBC 的输入长度不是 16 的倍数时返回
`ERR badreq input-length-not-multiple-of-16`。
**No padding**: ECB/CBC reject a non-multiple-of-16 input with
`ERR badreq input-length-not-multiple-of-16`.

### AES-XTS

| op | key | iv (tweak) | in |
|---|---|---|---|
| `aes-128-xts` | 32 | 16 | ≥ 16，任意（非整块触发密文窃取） |
| `aes-256-xts` | 64 | 16 | 同上 |

`in` 长度 **< 16 返回 `ERR badreq xts-requires-len-ge-16`**。这是 OpenSSL 的
真实行为（`probe-output.txt` 记录了 len=0..15 全部 `enc_update=0`），不是本预言机
额外加的约束；实现者必须知道 XTS 不接受短于一个分组的 data unit。
`in` shorter than 16 bytes returns `ERR badreq xts-requires-len-ge-16`. This is
OpenSSL's real behaviour (see `probe-output.txt`, where len 0..15 all give
`enc_update=0`), not an extra restriction invented here.

### AES-GCM / AES-CCM / AES-OCB

| op | key | iv (nonce) | taglen |
|---|---|---|---|
| `aes-{128,192,256}-gcm` | 16/24/32 | 1..64 | 4,8,12,13,14,15,16 |
| `aes-{128,192,256}-ccm` | 16/24/32 | 7..13（L = 15 − nlen） | 偶数 4..16 |
| `aes-{128,192,256}-ocb` | 16/24/32 | 1..15 | **仅 16** |

CCM 的 nonce 长度决定 L：`nlen=13 → L=2`，`nlen=7 → L=8`，因此协议里只要给
nonce 长度即可覆盖 L=2..8 的全部组合。
The CCM nonce length determines L (`nlen=13 → L=2`, `nlen=7 → L=8`), so giving
the nonce length covers every L from 2 to 8.

OCB 的 tag 长度在 OpenSSL 3.0 中固定为 16；其它长度返回
`ERR unsupported ocb-tag-length-fixed-at-16-in-openssl-3.0`。
OpenSSL 3.0 fixes the OCB tag at 16 bytes; any other length returns that
`ERR unsupported`.

### AES-SIV

| op | key | iv | aad |
|---|---|---|---|
| `aes-{128,192,256}-siv` | 32/48/64 | 必须为 `-` | 0..8 个独立 AD 分量 |

* key 是 2 倍长度（`aes-128-siv` 用 32 字节）。
  The key is twice the AES key length (`aes-128-siv` takes 32 bytes).
* **tag 不在输出前缀**。加密返回 `OK ct=<hex> tag=<hex>`，解密要单独给 `tag=`。
  The tag is **not** a prefix of the output: encryption returns
  `OK ct=… tag=…` and decryption takes a separate `tag=` field. RFC 5297's wire
  format (tag || ciphertext) must be assembled by the caller.
* **空明文不支持**：OpenSSL 3.0 的 SIV provider 对 `inl == 0` 提前返回，
  `EncryptFinal_ex` 失败且 tag 保持全零，无法得到正确标签。因此
  `in=-` 返回 `ERR unsupported siv-empty-plaintext-not-supported-by-openssl-3.0`。
  **Empty plaintext is not supported**: OpenSSL 3.0's SIV provider returns
  early for `inl == 0`, `EncryptFinal_ex` fails and the tag stays zero, so no
  correct tag is obtainable. `in=-` therefore returns that `ERR unsupported`.

### SM4

| op | key | iv | 说明 |
|---|---|---|---|
| `sm4-ecb` | 16 | `-` | 16 的倍数 |
| `sm4-cbc` | 16 | 16 | 16 的倍数 |
| `sm4-cfb128` | 16 | 16 | 任意 |
| `sm4-ofb` | 16 | 16 | 任意 |
| `sm4-ctr` | 16 | 16 | 任意 |
| `sm4-gcm` | 16 | 1..64 | **本机 OpenSSL 3.0.13 不可用** |
| `sm4-ccm` | 16 | 7..13 | **本机 OpenSSL 3.0.13 不可用** |

`sm4-gcm` / `sm4-ccm` 在 Ubuntu 24.04 的 OpenSSL 3.0.13 上返回
`ERR unsupported sm4-gcm-not-provided-by-this-openssl`（见 `probe-output.txt`）。
它们的正确性由 `scripts/gen-kats.py` 用 `cryptography`（GCM）与
"在 OpenSSL SM4 分组密码上重建 CCM"（CCM）来校验。
Those two return `ERR unsupported …` on this OpenSSL build. Their correctness
is checked by `scripts/gen-kats.py` instead.

### ChaCha20 / Poly1305

| op | key | iv | 说明 |
|---|---|---|---|
| `chacha20` | 32 | 16 或 12 | 16 字节 = `counter(4, LE) \|\| nonce(12)`；12 字节时必须用 `counter=` 给计数器 |
| `chacha20-poly1305` | 32 | 12 | `taglen` 固定 16 |
| `poly1305` | 32 | `-` | `in` 是待认证消息，输出 16 字节 tag |

`chacha20` 的两种形式在协议层是等价的：`iv=<12 字节> counter=N` 会被拼成
`N(小端 4 字节) || nonce`，与直接给 16 字节 `iv` 完全一致。差分测试应两种都覆盖。
The two `chacha20` forms are equivalent: `iv=<12 bytes> counter=N` is assembled
into `N (4 bytes LE) || nonce`, identical to passing 16 bytes of `iv`.

### MAC / 哈希 / KDF

| op | key | iv | 其它 |
|---|---|---|---|
| `aes-128-cmac` / `aes-256-cmac` | 16/32 | `-` | `in` 为消息，输出 16 字节 |
| `aes-128-gmac` / `aes-256-gmac` | 16/32 | 12 | `aad` 为被认证数据，输出 16 字节 |
| `ghash` | 16 | 12 | `aad` + `in`（密文），输出 16 字节 GHASH |
| `sha256` | `-` | `-` | `in` 为消息 |
| `hkdf-sha256` | 任意（IKM） | `-` | `aad` #1 = salt，#2 = info；`len` = 输出长度 |

`ghash` 的推导方式：OpenSSL 不导出独立 GHASH，预言机用
`tag = GHASH(H,A,C) xor E_K(J0)`（GCM 定义）反推，并在内部验证重加密后的密文
与输入逐字节相同，否则报 `ERR selfcheck`。
`ghash` derivation: OpenSSL exports no standalone GHASH, so the oracle inverts
the GCM definition and verifies that re-encryption reproduces the input
ciphertext exactly (otherwise `ERR selfcheck`).

---

## 4. 自校验 / Mandatory self-check

所有**可逆**算子（分组、流、XTS、ChaCha20、全部 AEAD）在返回结果前都会做一次
反向运算：
Every **reversible** operator (block, stream, XTS, ChaCha20, all AEADs) performs
the inverse operation before answering:

* `dir=enc` → 用刚得到的密文/tag 解密，必须得到原明文。
  Decrypt the freshly produced ciphertext/tag and compare with the input.
* `dir=dec` → 用刚得到的明文重新加密，密文与 tag 都必须与输入一致。
  Re-encrypt the recovered plaintext and compare both ciphertext and tag.

不一致时输出 `ERR selfcheck …`，**不会**输出 `OK`。因此 `OK` 同时意味着
"OpenSSL 算出来了" 和 "回环自洽"。
A mismatch prints `ERR selfcheck …` and never `OK`, so `OK` means both
"OpenSSL computed it" and "the round trip is consistent".

---

## 5. 批量随机模式 / Batch random mode

```
ossl_oracle --repeat N --seed S [--algo NAME] [--emit-requests]
ossl_oracle --list
```

* `--repeat N`：内部生成 N 条随机请求并逐条自检。
  Generates N random requests internally, each self-checked.
* `--seed S`：确定性 PRNG（xorshift64*）。**相同 seed 与参数产出完全相同的字节**，
  这是 `scripts/gen-vectors.sh` 幂等的基础。
  Deterministic PRNG (xorshift64*). The same seed and arguments produce
  byte-identical output, which is what makes `scripts/gen-vectors.sh`
  idempotent.
* `--algo NAME`：只生成该算法；省略时按算法表轮转。
  Restrict to one algorithm; otherwise the algorithm table is cycled.
* `--emit-requests`：在每条结果前打印 `REQ <请求行>`，便于人工复核与回放。
  Prints `REQ <request>` before each result, for review and replay.

随机长度取自集合
`{0,1,2,15,16,17,31,32,33,63,64,65,127,128,129,255,256,257,511,512,513,1023,1024,1025,4096,16384}`，
ECB/CBC 取 16 的倍数，XTS 取 ≥ 16，AEAD 与 AAD 取同一集合（并截断到 2048 以控制体积）。
Random lengths come from that set; ECB/CBC round down to a multiple of 16, XTS
requires at least 16, AEAD payloads and AAD use the same set (truncated to 2048
to keep the corpus small).

---

## 6. 示例 / Examples

```
$ printf '%s\n' \
  'aes-128-ecb key=000102030405060708090a0b0c0d0e0f in=00112233445566778899aabbccddeeff' \
  'aes-128-gcm key=00000000000000000000000000000000 iv=000000000000000000000000 in=- taglen=16' \
  'aes-128-ccm key=c0c1c2c3c4c5c6c7c8c9cacbcccdcecf iv=00000003020100a0a1a2a3a4a5 aad=0001020304050607 in=08090a0b0c0d0e0f1011121314151617 taglen=4' \
  'aes-128-siv key=fffefdfcfbfaf9f8f7f6f5f4f3f2f1f0f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff aad=101112131415161718191a1b1c1d1e1f2021222324252627 in=112233445566778899aabbccddee' \
  'sm4-gcm key=0123456789abcdeffedcba9876543210 iv=00001234567800000000abcd in=00' \
  | ./ossl_oracle
OK 69c4e0d86a7b0430d8cdb78070b4c55a
OK ct=- tag=58e2fccefa7e3061367f1d57a4e7455a
OK ct=588c979a61c663d2f066d0c2c0f98980 tag=fcce1a13
OK ct=40c02b9690c4dc04daef7f6afe5c tag=85632d07c6e8f37f950acd320a2ecc93
ERR unsupported sm4-gcm-not-provided-by-this-openssl
```

---

## 7. 版本 / Version

协议版本 1（2026-10）。任何不兼容变更必须提升此版本号并同步
`scripts/oracle-diff.sh`。
Protocol version 1 (2026-10). Any incompatible change must bump this number
and update `scripts/oracle-diff.sh`.
