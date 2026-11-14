# 流式用法与分片规则 / Streaming and fragmentation

简体中文 | [English](streaming.en.md)

---

## 为什么需要流式

一次性 API 要求整条消息在一个缓冲区里。4 GiB 的消息不能这样处理，而且把整个
明文装进内存本身就是一个安全风险（内存转储、swap）。

流式 API 让你按任意分片喂数据，上下文保持状态。

---

## 可用的流式构造

| 模式 | 上下文类型 | 大小 | 上下文字节 |
| --- | --- | --- | --- |
| GCM | `aead_gcm_stream` | 512 | `AEAD_GCM_STREAM_BYTES` |
| CCM | `aead_ccm_stream` | 512 | `AEAD_CCM_STREAM_BYTES` |
| EAX | `aead_eax_stream` | 576 | `AEAD_EAX_STREAM_BYTES` |
| OCB | `aead_ocb_stream` | 576 | `AEAD_OCB_STREAM_BYTES` |
| ChaCha20-Poly1305 | `aead_ccp_stream` | 256 | `AEAD_CCP_STREAM_BYTES` |
| 运行时选择 | `aead_any_stream` | 576 | `AEAD_ANY_STREAM_BYTES` |

**SIV 与 GCM-SIV 没有流式 API。** 两者的标签都由整个明文算出，所以增量 API
将不得不缓冲整条消息，与"不分配"的设计矛盾。没有函数是表达这一点的诚实方式。
它们的 `init_stream` 返回 `AEAD_ERR_NOT_SUPPORTED`。

---

## 完整流程

### C（GCM）

```c
aead_key key;
aead_gcm_stream enc;
aead_status st;
size_t off, produced, total = 0;

st = aead_key_init(&key, AEAD_CIPHER_AES_256, key_bytes, 32);
st = aead_gcm_stream_init(&enc, &key, nonce, 12,
                          aad_len, 1,       /* AAD 长度已知 */
                          msg_len, 1,       /* 消息长度已知 */
                          16);              /* tag 长度 */
st = aead_gcm_stream_aad(&enc, aad, aad_len);

for (off = 0; off < msg_len; ) {
    size_t n = msg_len - off < CHUNK ? msg_len - off : CHUNK;
    st = aead_gcm_stream_update(&enc, pt + off, n, chunk_out, sizeof(chunk_out),
                                &produced);
    /* 关键：按 produced 追加，不要假定 produced == n */
    memcpy(ct + total, chunk_out, produced);
    total += produced;
    off += n;
}

st = aead_gcm_stream_final_encrypt(&enc, chunk_out, sizeof(chunk_out),
                                   &produced, tag, 16);
memcpy(ct + total, chunk_out, produced);
total += produced;

aead_gcm_stream_clear(&enc);
aead_key_clear(&key);
```

可编译的完整示例：`docs/snippets/snippet_streaming.c`。

### C++（OCB，展示延迟输出）

```cpp
aead::key key;
aead::key_init(key, AEAD_CIPHER_AES_256, key_bytes, 32);
aead::aead_cipher cipher = aead::aead_cipher::of(key, AEAD_MODE_OCB, 16);

aead::aead_stream enc;
cipher.init_stream(enc, nonce, 12, aad_len, true, msg_len, true);
enc.aad(aad, aad_len);

std::vector<std::uint8_t> ct;
std::vector<std::uint8_t> scratch(128);
for (std::size_t off = 0; off < msg_len; ) {
    std::size_t n = std::min<std::size_t>(msg_len - off, 41);
    std::size_t produced = 0;
    enc.update(pt + off, n, scratch.data(), scratch.size(), &produced);
    ct.insert(ct.end(), scratch.data(), scratch.data() + produced);
    off += n;
}
std::uint8_t tag[16];
std::size_t produced = 0;
enc.final_encrypt(scratch.data(), scratch.size(), &produced, tag, 16);
ct.insert(ct.end(), scratch.data(), scratch.data() + produced);
```

可编译的完整示例：`docs/snippets/snippet_cpp_streaming.cpp`。

---

## 分片规则（必须记住的几条）

### 规则 1：`*out_len` 可以小于 `len`

| 模式 | `*out_len` |
| --- | --- |
| GCM | 每次等于 `len` |
| CCM | 每次等于 `len` |
| EAX | 每次等于 `len` |
| ChaCha20-Poly1305 | 每次等于 `len` |
| **OCB** | **可能比 `len` 少最多 15** |

OCB 的最后明文残块使用 `Offset_*`，而它只有在消息结束时才确定。余量由
`final` 调用输出。

**永远不要写 `memcpy(out, chunk, len)`。永远写 `memcpy(out, chunk, produced)`。**

### 规则 2：`update(0)` 是纯空操作

它验证参数、设 `*out_len = 0`，并且**不推进阶段**。所以：

```c
s.aad(aad, aad_len);
s.update(NULL, 0, NULL, 0, &produced);   /* 仍在 AAD 阶段 */
s.update(pt, 10, out, 10, &produced);    /* 现在进入 DATA 阶段 */
```

`update(0)` 不会让"数据之后还能加 AAD"变成合法。

### 规则 3：AAD 必须在第一次 `update()` 之前

数据之后加 AAD 是 `AEAD_ERR_STATE`。GCM 的标签在密文之前覆盖 AAD，接受迟到的
AAD 将需要缓冲整条消息。

### 规则 4：长度未知时用 `len_known = 0`

```c
/* 长度未知 */
aead_gcm_stream_init(&enc, &key, nonce, 12, 0, 0, 0, 0, 16);

/* CCM 与 GCM-SIV 要求长度已知 */
aead_ccm_stream_init(&enc, &key, nonce, 12, aad_len, msg_len, 16);
```

`aad_len_known` / `msg_len_known` 是 **`int`，不是 `size_t`**。

CCM 与 GCM-SIV **要求**长度事先给出（它们的第一个 MAC 块编码了长度），所以
对它们 `len_known` 必须为 1，否则 `AEAD_ERR_INVALID_ARG`。

长度未知时，实现无法预检算法长度上限，而会在越界发生时检测到
（`AEAD_ERR_LENGTH_LIMIT`）。

### 规则 5：解密输出在 `final` 之前是暂定的

流式解密**无法**清零已经输出的内容。所以：

- `update` 产出的字节在 `final_decrypt()` 返回 `AEAD_OK` 之前**不可采信**。
- 失败时调用方必须丢弃全部暂定输出。
- `final_decrypt` 会清零**本次调用**写入的尾随字节，但不会清零之前 `update`
  已经写入的内容。

**需要在失败时绝不暴露明文？** 用一次性 API（它清零整个 out 缓冲区），或者
两遍法：

```c
/* 第一遍：只验证标签，不产出明文 */
aead_aead_params p = { ... };
p.flags = AEAD_FLAG_VERIFY_ONLY;
p.out = NULL;
p.out_cap = 0;
st = aead_open(&p);
if (st != AEAD_OK) {
    /* 明文从未被写过。 */
    return;
}

/* 第二遍：标签已确认，安全地解密 */
p.flags = AEAD_FLAG_NONE;
p.out = plaintext;
p.out_cap = plaintext_cap;
st = aead_open(&p);
```

可编译示例：`docs/snippets/snippet_security.c`。

### 规则 6：错误之后上下文可能不可用

| 错误 | 之后上下文状态 |
| --- | --- |
| `AEAD_ERR_NULL_PTR` | 仍可用，可重试 |
| `AEAD_ERR_BUFFER_TOO_SMALL` | 仍可用，可重试（用更大的缓冲区） |
| `AEAD_ERR_OVERLAP` | 仍可用，可重试 |
| `AEAD_ERR_STATE` | **失败状态**，直到被清除前每次调用返回 `AEAD_ERR_STATE` |
| `AEAD_ERR_COUNTER_EXHAUSTED` | **失败状态** |
| `AEAD_ERR_LENGTH_LIMIT` | **失败状态** |

计数器耗尽在写入第一个字节之前检测，所以每次错误时 `out` 都不被触碰。

### 规则 7：`in == out` 支持，部分重叠不支持

```c
/* OK：精确就地 */
s.update(buf, len, buf, len, &produced);

/* AEAD_ERR_OVERLAP：部分重叠 */
s.update(buf, len, buf + 3, len, &produced);
```

### 规则 8：流式上下文复制密钥调度

init 之后可以立即清除源 `aead_key`，流不受影响：

```c
aead_gcm_stream_init(&enc, &key, ...);
aead_key_clear(&key);          /* 安全：enc 有自己的副本 */
aead_gcm_stream_update(&enc, ...);   /* 正常工作 */
```

---

## 运行时选择模式（`aead_any_stream`）

```c
aead_any_stream st;
st = aead_any_stream_init(&st, mode, &key, nonce, nonce_len,
                          aad_len, 1, msg_len, 1, tag_len);
/* 之后用 aead_any_stream_aad / _update / _final_encrypt / _final_decrypt */
```

支持 GCM、CCM、EAX、OCB。**SIV/GCM-SIV 返回 `AEAD_ERR_NOT_SUPPORTED`**，
ChaCha20-Poly1305 请用其专用函数。

`aead_any_stream` 是 576 字节（最大每模式流的大小），不是各模式之和。

C++ 的 `aead::aead_stream` 封装了它，并额外支持 ChaCha20-Poly1305
（通过 `init_raw` / `init_raw_decrypt`）。

---

## 常见错误

| 症状 | 原因 |
| --- | --- |
| 密文长度对不上 | 用了 `len` 而不是 `produced` 追加 |
| `AEAD_ERR_STATE` | AAD 在数据之后；或之前有错误进入了失败状态 |
| `AEAD_ERR_INVALID_ARG` | CCM/GCM-SIV 传了 `len_known = 0` |
| `AEAD_ERR_NOT_SUPPORTED` | 对 SIV/GCM-SIV 调了流式 init |
| 解密成功但明文错误 | 用了暂定输出；检查是否在 `final` 之前就消费了 |

---

## 另见

- [`aead_aead.h`](../api/aead_aead.zh.md) — 每个流式函数的完整参考
- [security.zh.md](security.zh.md) — 两遍解密法与失败语义
- `docs/snippets/snippet_streaming.c` / `snippet_cpp_streaming.cpp` — 可编译示例
