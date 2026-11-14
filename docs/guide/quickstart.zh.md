# 快速开始 / Quick start

简体中文 | [English](quickstart.en.md)

---

## 最小可用示例 / Minimal working example

### C

完整可编译版本：`docs/snippets/snippet_c_quickstart.c`
（由 `scripts/check-doc-snippets.sh` 编译并运行）。

```c
#include <aead/aead.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    uint8_t key_bytes[16] = { /* 你的密钥 */ };
    uint8_t nonce[12]     = { /* 每条消息唯一的 nonce */ };
    uint8_t aad[16]       = { /* 关联数据 */ };
    uint8_t plaintext[64] = { /* 明文 */ };
    uint8_t ciphertext[64];
    uint8_t recovered[64];
    uint8_t tag[16];
    aead_key key;
    aead_status st;

    /* 1. 展开密钥。所有 AES 模式与 AEAD 共用这一个上下文。 */
    st = aead_key_init(&key, AEAD_CIPHER_AES_128, key_bytes, sizeof(key_bytes));
    if (st != AEAD_OK) {
        fprintf(stderr, "key_init: %s\n", aead_status_str(st));
        return 1;
    }

    /* 2. 加密。 */
    st = aead_gcm_seal(&key, nonce, sizeof(nonce), aad, sizeof(aad), plaintext,
                       sizeof(plaintext), ciphertext, sizeof(ciphertext), tag,
                       sizeof(tag));
    if (st != AEAD_OK) {
        fprintf(stderr, "seal: %s\n", aead_status_str(st));
        aead_key_clear(&key);
        return 1;
    }

    /* 3. 解密。认证失败时整个 out 缓冲区被清零。 */
    st = aead_gcm_open(&key, nonce, sizeof(nonce), aad, sizeof(aad), ciphertext,
                       sizeof(ciphertext), recovered, sizeof(recovered), tag,
                       sizeof(tag));
    if (st != AEAD_OK) {
        fprintf(stderr, "open: %s\n", aead_status_str(st));
        aead_key_clear(&key);
        return 1;
    }

    /* 4. 用完清零。 */
    aead_key_clear(&key);
    return 0;
}
```

### C++

完整可编译版本：`docs/snippets/snippet_cpp_quickstart.cpp`。

```cpp
#include <aead/aead.hpp>
#include <cstdio>
#include <cstring>

int main()
{
    std::uint8_t key_bytes[16];
    std::uint8_t nonce[12];
    std::uint8_t plaintext[64];
    std::uint8_t ciphertext[64];
    std::uint8_t recovered[64];
    std::uint8_t tag[16];

    /* 1. RAII 密钥：作用域结束时自动清零。 */
    aead::key key;
    aead_status st =
        aead::key_init(key, AEAD_CIPHER_AES_128, key_bytes, sizeof(key_bytes));
    if (st != AEAD_OK) {
        return 1;
    }

    /* 2. 把 (密钥, 模式, 标签长度) 绑定成门面。它不拥有任何东西。 */
    aead::aead_cipher gcm = aead::aead_cipher::of(key, AEAD_MODE_GCM, 16);

    st = gcm.seal(nonce, sizeof(nonce), nullptr, 0, plaintext,
                  sizeof(plaintext), ciphertext, sizeof(ciphertext), tag,
                  sizeof(tag));
    if (st != AEAD_OK) {
        return 1;
    }

    st = gcm.open(nonce, sizeof(nonce), nullptr, 0, ciphertext,
                  sizeof(ciphertext), recovered, sizeof(recovered), tag,
                  sizeof(tag));
    if (st != AEAD_OK) {
        return 1;
    }

    return 0; /* aead::key 在此析构并清零 */
}
```

---

## 关键点 / The things that matter

### 1. `aead_key` 服务同一密码的所有模式

一次 `aead_key_init(&key, AEAD_CIPHER_AES_256, ...)` 之后，GCM、CCM、EAX、OCB、
CBC、CTR、XTS、CMAC 都可以用同一个 `key`。不需要为每个模式重新展开。

原因：密钥调度在 `aead_key` 里，而 `aead_key` 在 init 时**立即**计算了每个模式
需要的常数（GCM 的 H、OCB 的 L_*、CMAC 的 K1/K2）。这就是为什么
`const aead_key *` 真正不可变，可以跨线程共享。

### 2. SIV 与 ChaCha20-Poly1305 需要不同的密钥类型

| 模式 | 密钥类型 |
| --- | --- |
| GCM / CCM / EAX / OCB / SM4-GCM / SM4-CCM | `aead_key` |
| SIV / GCM-SIV | `aead_siv_key`（双密钥，`key_len` = 2 × 密钥大小） |
| ChaCha20-Poly1305 / XChaCha20-Poly1305 | 原始 32 字节（**不是** `aead_key`） |

ChaCha20 没有密钥调度，所以它不接受 `aead_key`。C++ 门面用
`aead::aead_cipher::of_raw(key32, mode, tag_len)`。

### 3. Nonce 长度是模式约束，不是建议

| 模式 | nonce 长度 |
| --- | --- |
| GCM | 1..2^32-1（12 是快路径） |
| CCM | 7..13 |
| EAX | 1..2^32-1 |
| OCB | 1..15 |
| SIV | 任意，含 0 |
| GCM-SIV | **恰好 12** |
| ChaCha20-Poly1305 | **恰好 12** |
| XChaCha20-Poly1305 | **恰好 24** |

错误长度是 `AEAD_ERR_NONCE_LEN`，不是静默接受。

### 4. 一次性解密失败会清零整个输出缓冲区

```c
st = aead_gcm_open(&key, nonce, 12, NULL, 0, ct, ct_len, out, out_cap, tag, 16);
if (st == AEAD_ERR_AUTH_FAILED) {
    /* out[0 .. out_cap) 全部是零。不需要自己清。 */
}
```

清零的是 `out_cap` 而不是 `in_len`，因为同一缓冲区里可能有上一次操作残留的
明文，观察者可能恢复它。

**其他错误不清零**，因为所有验证都在第一次写入之前完成，`out` 根本没被碰过。

### 5. 认证失败就是 `AEAD_ERR_AUTH_FAILED`，不要细分

标签不匹配、AAD 被篡改、密文被篡改，全都返回 `AEAD_ERR_AUTH_FAILED`。这是
有意的：细分会给出一个旁路信道。

同理，PKCS#7 填充错误也返回 `AEAD_ERR_AUTH_FAILED`，所以调用方无法意外构造
填充 oracle。

### 6. `AEAD_ERR_AUTH_FAILED` ≠ `AEAD_ERR_CTX_CORRUPT`

- `AEAD_ERR_AUTH_FAILED`（-15）：数据不可信但结构合法。
- `AEAD_ERR_CTX_CORRUPT`（-17）：上下文本身不是有效上下文（magic/kind 不匹配）。

把前者误判为后者会把伪造接受变成内部错误。**一个默认构造的
`aead::key` 传给 `aead_aes_encrypt_block()` 返回的是 `AEAD_ERR_CTX_CORRUPT`，
不是 `AEAD_ERR_STATE`**——因为全零上下文的 magic 不匹配。

---

## 构建与链接

```sh
bash scripts/build-wsl.sh release native
```

CMake：

```cmake
find_package(aead REQUIRED)
target_link_libraries(myapp PRIVATE aead::aead)     # C
target_link_libraries(myapp PRIVATE aead::cxx)      # C++（自动带 aead）
```

手动编译：

```sh
gcc -std=c99 -Iinclude myapp.c build/wsl-release-native/libaead.a
g++ -std=c++11 -Iinclude myapp.cpp build/wsl-release-native/libaead.a
```

**C++ 不需要额外的目标文件**：`aead.hpp` 是 header-only。

---

## 程序启动时的第一件事

```c
if (aead_check_abi() != AEAD_OK) {
    /* 头文件与库版本不匹配。在分配任何上下文之前退出。 */
}
```

这是发现"头文件与库不匹配"的唯一手段。否则这类错误会以内存破坏的形式出现。

可选：

```c
aead_init();           /* 在确定时点支付 CPUID 开销 */
aead_selftest_all();   /* 运行所有已编入后端的 KAT */
```

两者都**不是必需的**：每个入口点都会惰性初始化。

---

## 下一步

- [streaming.zh.md](streaming.zh.md) — 处理大于内存的消息
- [backends.zh.md](backends.zh.md) — 控制用哪个后端
- [security.zh.md](security.zh.md) — 安全模型与失败语义
- [digests.zh.md](digests.zh.md) — 摘要与 XOF
- [post-quantum.zh.md](post-quantum.zh.md) — ML-KEM / ML-DSA
