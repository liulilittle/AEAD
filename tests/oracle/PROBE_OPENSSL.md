# OpenSSL 能力探测结论 / OpenSSL capability probe results

本文件记录 `tests/oracle/probe-openssl.c` 在目标机器上的真实结论。原始输出见
`probe-output.txt`（同一目录，程序直接重定向所得，未手工修改）。
This file records the measured results of `probe-openssl.c` on the target
machine. The raw output is `probe-output.txt`, produced by redirecting the
program and never hand-edited.

环境 / Environment:

```
OpenSSL 3.0.13 30 Jan 2024 (Library: OpenSSL 3.0.13 30 Jan 2024)
Ubuntu 24.04.3 LTS, WSL2, x86_64
gcc (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0
```

编译与运行 / Build and run:

```bash
cd tests/oracle
gcc -std=c99 -O2 -Wall -Wextra -Werror -o probe-openssl probe-openssl.c -lcrypto
./probe-openssl > probe-output.txt
```

---

## 1. 算法可用性矩阵 / Availability matrix

`EVP_CIPHER_fetch(NULL, name, NULL)`，provider 为 `default`。

| 名称 name | 可用? | 备注 |
|---|---|---|
| `AES-128/192/256-ECB` | YES | |
| `AES-128/192/256-CBC` | YES | |
| `AES-128/192/256-CFB` | YES | **注意名字是 `AES-128-CFB`，不是 `-CFB128`**；`-CFB128` fetch 返回 NULL |
| `AES-128/192/256-OFB` | YES | |
| `AES-128/192/256-CTR` | YES | |
| `AES-128-XTS` / `AES-256-XTS` | YES | `EVP_aes_128_xts()` 也存在 |
| `AES-128/192/256-GCM` | YES | |
| `AES-128/192/256-CCM` | YES | |
| `AES-128/192/256-OCB` | YES | `EVP_aes_128_ocb()` 存在；**tag 长度只能是 16** |
| `AES-128/192/256-SIV` | YES | **无 legacy accessor**（`EVP_aes_128_siv` 在 3.0 头文件里不存在），只能 `EVP_CIPHER_fetch` |
| `AES-128-GCM-SIV` | **no** | 3.0 未提供；无 `EVP_aes_128_gcm_siv` |
| `SM4-ECB` / `-CBC` / `-CFB128` / `-OFB` / `-CTR` | YES | `EVP_sm4_ecb()` 等存在 |
| `SM4-GCM` | **no** | 无 `EVP_sm4_gcm`；fetch 返回 NULL |
| `SM4-CCM` | **no** | 无 `EVP_sm4_ccm`；fetch 返回 NULL |
| `SM4-XTS` | **no** | 3.0 未提供 |
| `ChaCha20` | YES | |
| `ChaCha20-Poly1305` | YES | |
| `POLY1305` (EVP_MAC) | YES | 通过 `OSSL_MAC_PARAM_KEY` 传 32 字节 key |
| `GMAC` (EVP_MAC) | YES | 需要 `cipher`+`key`+`iv` 三个参数 |
| `CMAC` (EVP_MAC) | YES | 需要 `cipher` 参数（如 `AES-128-CBC`） |
| `HKDF` (EVP_KDF) | YES | |
| `SHA256` (EVP_MD) | YES | |

---

## 2. XTS 短块行为 / XTS short data-unit behaviour

固定 key=00..1f（32 字节），tweak=10..1f。逐长度测试：
key 32 bytes, tweak 10..1f, one length per row:

```
len  enc_init enc_update enc_final outlen  dec_ok  roundtrip
0    1        0          1         0       0       0
1    1        0          1         0       0       0
...
15   1        0          1         0       0       0
16   1        1          1         16      1       1
17   1        1          1         17      1       1
20   1        1          1         20      1       1
```

结论：**`len < 16` 时 `EVP_EncryptUpdate` 直接返回 0**，不是"输出 0 字节"。
`len >= 16` 的非整块长度（17、20…）正常工作并正确回环，即密文窃取可用。
Conclusion: for `len < 16`, `EVP_EncryptUpdate` returns 0 outright (it does not
merely emit zero bytes). Lengths ≥ 16 that are not block aligned work and round
trip, i.e. ciphertext stealing is available.

---

## 3. SIV 行为 / SIV behaviour

`AES-128-SIV`，key = 32 字节，`init(iv=NULL)` 成功；`init(iv=12 字节)` 也返回 1
（IV 被忽略）。

加密 32 字节明文：

```
pt update  1
final      1 (outl2=0)
total outlen  32          <- 只有密文，没有 tag
out  4d8ff8c1eb470e41bcc9f4017523909a5839c066714c2e0acdffd054b2947cfb
```

即 **`EVP_EncryptUpdate` 的输出长度等于明文长度**，tag 必须另外用
`EVP_CTRL_AEAD_GET_TAG` 取。把 `tag||ct` 作为输入再解密（不 `SET_TAG`）
得到 `upd=0 fin=0`，即失败。
The ciphertext output length equals the plaintext length; the tag is separate
and must be fetched with `EVP_CTRL_AEAD_GET_TAG`. Feeding `tag||ct` without
`SET_TAG` fails (`upd=0 fin=0`).

空明文（`inl == 0`）时 `EncryptFinal_ex` 返回 0，`GET_TAG` 虽返回 1 但 tag 全零：

```
no aad, empty pt             fin=0 n1=0 n2=0 tag=1 00000000000000000000000000000000
aad, empty pt                fin=0 n1=16 n2=0 tag=1 00000000000000000000000000000000
no aad, 1 byte pt            fin=1 n1=1 n2=0 tag=1 4fea41846e54eb6af7cecb8e91ac6382
aad, 1 byte pt               fin=1 n1=1 n2=0 tag=1 cf49d8c9dbede761dbaf9b407424d531
```

根因（OpenSSL 源码 `providers/implementations/ciphers/cipher_aes_siv.c`）：
`siv_cipher()` 里 `if (out != NULL) { if (inl == 0) { *outl = 0; return 1; } }`
—— 空输入被当成"空操作"提前返回，从未进入 `ossl_siv128_encrypt()`，
所以 `siv_stream_final()` 里的 `ossl_siv128_finish()` 失败，tag 未被写入。
Root cause: `siv_cipher()` returns early for `inl == 0`, so the empty message
never reaches the S2V state and `ossl_siv128_finish()` fails.

---

## 4. OCB nonce / tag 行为 / OCB nonce and tag behaviour

nonce 长度 1..15 全部可用（`SET_IVLEN` 成功、`key_init` 成功）；
**nonce 长度 16 时 `SET_IVLEN` 返回 0**（OCB 要求 nonce ≤ 15 字节）。
Nonce lengths 1..15 all work; length 16 makes `SET_IVLEN` return 0 (OCB
requires at most 15 bytes).

tag 长度：

```
taglen=1 .. 15   get_tag=0
taglen=16        get_tag=1  tag=18b540e79c0b30ebc0326b2632b56073
```

即 **OCB 的 tag 长度在 OpenSSL 3.0 里固定为 16 字节**，RFC 7253 允许的
64/96 位 tag 无法通过 EVP 取出。
OCB's tag length is fixed at 16 bytes in OpenSSL 3.0.

---

## 5. CCM nonce/tag 矩阵 / CCM nonce and tag matrix

nonce 7..13（L=8..2）× taglen 4,6,…,16 全部成功：

```
nonce_len L  taglen set_ivlen set_tag key_init upd fin get_tag
7         8  4      1          1       1        1   1   1
...
13        2  16     1          1       1        1   1   1
```

nonce 6（L=9）与 14（L=1）的 `SET_IVLEN` 返回 0，即 **CCM 的 nonce 必须是
7..13 字节**（L 只能是 2..8）。
Nonce 6 and 14 are rejected, i.e. CCM nonces must be 7..13 bytes (L = 2..8).

加密时必须先预告明文总长，见 `README.md` §"CCM 的参数顺序"。
The total plaintext length must be announced first; see `README.md`.

---

## 6. GCM nonce/tag 矩阵 / GCM nonce and tag matrix

nonce 1..64 全部可用（`SET_IVLEN` 与 `key_init` 均返回 1），taglen 4/8/12/16
全部可用。抽样输出：

```
nonce_len taglen set_ivlen key_init upd fin get_tag
1         4      1          1        1   1   1
2         16     1          1        1   1   1
12        16     1          1        1   1   1
60        16     1          1        1   1   1
64        16     1          1        1   1   1
```

---

## 7. ChaCha20 / Poly1305

* `EVP_chacha20` 接受 16 字节 IV；key=00..1f、iv=00..0f 时前 16 字节 keystream
  为 `b65b70a716fa878f7d6016e6d859ca17`。
* `EVP_chacha20` **也接受 12 字节 IV**（计数器固定 0），但无法指定初始计数器。
* `EVP_chacha20_poly1305` 只接受 12 字节 nonce；`SET_IVLEN=8` 返回 0 并报
  `invalid iv length`。
* `EVP_MAC` 的 `POLY1305` 可用，key 32 字节、消息 16 个 0 时 tag 为
  `5092d416599bdd1f62a4e6286badef31`。

---

## 8. CMAC / GMAC

* `CMAC` 需要 `OSSL_MAC_PARAM_CIPHER`（如 `AES-128-CBC`），key 由
  `EVP_MAC_init` 的 `key`/`keylen` 传入。`AES-128` + 16 字节消息
  （00..0f）得 `7bcfbbca7a2ea68b966fc5399f74809e`。
* `GMAC` 需要 `cipher` + `key` + `iv` 三个 `OSSL_PARAM`；key=00..0f、
  iv=12 个 0、msg=00..0f 得 `4d1f06b70f92ca320f8d91cee03e379e`。
* 注意 `EVP_MAC_init` 的 `key` 参数对 GMAC 必须为 `NULL`（key 走 params），
  对 CMAC 必须传 key（不能走 params），两者的约定不同。
  GMAC takes the key through params with `EVP_MAC_init(key=NULL)`; CMAC takes it
  as the `key` argument. The two conventions differ.

---

## 9. 对交付物的影响 / Impact on the deliverables

| 结论 | 影响 |
|---|---|
| SM4-GCM / SM4-CCM / SM4-XTS / AES-GCM-SIV 不可用 | 预言机对这些返回 `ERR unsupported`；KAT 改由 `cryptography` 与"在 SM4 分组密码上重建 CCM"校验 |
| OCB tag 固定 16 | RFC 7253 的 96 位 tag 向量在 `verify_kats` 中标记 SKIP，由 pycryptodome 校验 |
| XTS 拒绝 len<16 | 预言机与 CAVP 向量筛选都排除 `< 16` 字节的 data unit |
| SIV tag 不在前缀 | 协议把 tag 作为独立字段；文档显式提醒实现者 |
| SIV 空明文无 tag | 预言机返回 `ERR unsupported`；`kat_siv.h` 不含空明文向量 |
| CCM 需长度预告 | 预言机的 `aead_evp()` 对 CCM 先做一次长度 `Update` |
| EAX / XChaCha20 不可用 | `verify_kats.c` 内置 EAX 参考实现；XChaCha20 标记 SKIP 并由 pycryptodome 校验 |
