# Streaming and fragmentation

English | [简体中文](streaming.zh.md)

---

## Why streaming

The one-shot API requires the whole message in one buffer. A 4 GiB message cannot
be handled that way, and holding an entire plaintext in memory is itself a
security risk (memory dumps, swap).

The streaming API lets you feed data in arbitrary fragments while the context
keeps the state.

---

## Which constructions stream

| Mode | Context type | Size | Bytes macro |
| --- | --- | --- | --- |
| GCM | `aead_gcm_stream` | 512 | `AEAD_GCM_STREAM_BYTES` |
| CCM | `aead_ccm_stream` | 512 | `AEAD_CCM_STREAM_BYTES` |
| EAX | `aead_eax_stream` | 576 | `AEAD_EAX_STREAM_BYTES` |
| OCB | `aead_ocb_stream` | 576 | `AEAD_OCB_STREAM_BYTES` |
| ChaCha20-Poly1305 | `aead_ccp_stream` | 256 | `AEAD_CCP_STREAM_BYTES` |
| run-time selection | `aead_any_stream` | 576 | `AEAD_ANY_STREAM_BYTES` |

**SIV and GCM-SIV have no streaming API.** Both compute the tag from the entire
plaintext, so an incremental API would have to buffer the whole message,
contradicting the allocation-free design. The absence of a function is the honest
way to express that. Their `init_stream` returns `AEAD_ERR_NOT_SUPPORTED`.

---

## Full flow

### C (GCM)

```c
aead_key key;
aead_gcm_stream enc;
aead_status st;
size_t off, produced, total = 0;

st = aead_key_init(&key, AEAD_CIPHER_AES_256, key_bytes, 32);
st = aead_gcm_stream_init(&enc, &key, nonce, 12,
                          aad_len, 1,       /* AAD length known */
                          msg_len, 1,       /* message length known */
                          16);              /* tag length */
st = aead_gcm_stream_aad(&enc, aad, aad_len);

for (off = 0; off < msg_len; ) {
    size_t n = msg_len - off < CHUNK ? msg_len - off : CHUNK;
    st = aead_gcm_stream_update(&enc, pt + off, n, chunk_out, sizeof(chunk_out),
                                &produced);
    /* KEY POINT: append exactly `produced`, never assume produced == n */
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

Complete compilable example: `docs/snippets/snippet_streaming.c`.

### C++ (OCB, showing the delayed output)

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

Complete compilable example: `docs/snippets/snippet_cpp_streaming.cpp`.

---

## Fragmentation rules you must remember

### Rule 1: `*out_len` may be less than `len`

| Mode | `*out_len` |
| --- | --- |
| GCM | equals `len` on every call |
| CCM | equals `len` on every call |
| EAX | equals `len` on every call |
| ChaCha20-Poly1305 | equals `len` on every call |
| **OCB** | **may be up to 15 less than `len`** |

OCB's final partial plaintext block uses `Offset_*`, which is only known once the
message ends. The remainder is emitted by the `final` call.

**Never write `memcpy(out, chunk, len)`. Always write `memcpy(out, chunk, produced)`.**

### Rule 2: `update(0)` is a pure no-op

It validates the arguments, sets `*out_len = 0`, and does **not** advance the
phase. So:

```c
s.aad(aad, aad_len);
s.update(NULL, 0, NULL, 0, &produced);   /* still in the AAD phase */
s.update(pt, 10, out, 10, &produced);    /* now in the DATA phase */
```

`update(0)` does not make "AAD after data" legal.

### Rule 3: AAD must come before the first `update()`

AAD after data is `AEAD_ERR_STATE`. GCM's tag covers AAD before ciphertext, and
accepting late AAD would require buffering the whole message.

### Rule 4: use `len_known = 0` when the length is unknown

```c
/* length unknown */
aead_gcm_stream_init(&enc, &key, nonce, 12, 0, 0, 0, 0, 16);

/* CCM and GCM-SIV require the length */
aead_ccm_stream_init(&enc, &key, nonce, 12, aad_len, msg_len, 16);
```

`aad_len_known` / `msg_len_known` are **`int`, not `size_t`**.

CCM and GCM-SIV **require** the lengths up front (their first MAC block encodes
them), so for those modes `len_known` must be 1, otherwise `AEAD_ERR_INVALID_ARG`.

When the length is unknown, the implementation cannot pre-check the algorithm's
length bound and will instead detect an overrun when it happens
(`AEAD_ERR_LENGTH_LIMIT`).

### Rule 5: decryption output is tentative until `final`

Streaming decryption **cannot** zeroise what it already emitted. Therefore:

- Bytes produced by `update` must not be trusted until `final_decrypt()` returns
  `AEAD_OK`.
- On failure the caller must discard every tentative byte.
- `final_decrypt` zeroises the trailing bytes written by **that** call, but not
  what earlier `update` calls already wrote.

**Need plaintext to never be observable on failure?** Use the one-shot API (it
zeroises the whole out buffer), or the two-pass recipe:

```c
/* Pass 1: verify the tag only, produce no plaintext */
aead_aead_params p = { ... };
p.flags = AEAD_FLAG_VERIFY_ONLY;
p.out = NULL;
p.out_cap = 0;
st = aead_open(&p);
if (st != AEAD_OK) {
    /* Plaintext was never written. */
    return;
}

/* Pass 2: the tag is confirmed, decrypt safely */
p.flags = AEAD_FLAG_NONE;
p.out = plaintext;
p.out_cap = plaintext_cap;
st = aead_open(&p);
```

Compilable example: `docs/snippets/snippet_security.c`.

### Rule 6: after some errors the context is unusable

| Error | Context state afterwards |
| --- | --- |
| `AEAD_ERR_NULL_PTR` | still usable, retry allowed |
| `AEAD_ERR_BUFFER_TOO_SMALL` | still usable, retry with a larger buffer |
| `AEAD_ERR_OVERLAP` | still usable, retry allowed |
| `AEAD_ERR_STATE` | **failed state**: every later call returns `AEAD_ERR_STATE` until cleared |
| `AEAD_ERR_COUNTER_EXHAUSTED` | **failed state** |
| `AEAD_ERR_LENGTH_LIMIT` | **failed state** |

Counter exhaustion is detected before the first byte is written, so `out` is
untouched on every error.

### Rule 7: `in == out` is supported, partial overlap is not

```c
/* OK: exact in-place */
s.update(buf, len, buf, len, &produced);

/* AEAD_ERR_OVERLAP: partial overlap */
s.update(buf, len, buf + 3, len, &produced);
```

### Rule 8: a streaming context copies the key schedule

After init you may clear the source `aead_key` immediately; the stream is
unaffected:

```c
aead_gcm_stream_init(&enc, &key, ...);
aead_key_clear(&key);          /* safe: enc has its own copy */
aead_gcm_stream_update(&enc, ...);   /* works normally */
```

---

## Run-time mode selection (`aead_any_stream`)

```c
aead_any_stream st;
st = aead_any_stream_init(&st, mode, &key, nonce, nonce_len,
                          aad_len, 1, msg_len, 1, tag_len);
/* then aead_any_stream_aad / _update / _final_encrypt / _final_decrypt */
```

Supports GCM, CCM, EAX, OCB. **SIV/GCM-SIV return `AEAD_ERR_NOT_SUPPORTED`**; use
the dedicated function for ChaCha20-Poly1305.

`aead_any_stream` is 576 bytes (the size of the largest per-mode stream), not the
sum of the per-mode sizes.

The C++ `aead::aead_stream` wraps it and additionally supports
ChaCha20-Poly1305 (via `init_raw` / `init_raw_decrypt`).

---

## Common mistakes

| Symptom | Cause |
| --- | --- |
| ciphertext length is wrong | appended `len` instead of `produced` |
| `AEAD_ERR_STATE` | AAD after data; or a previous error put the context in the failed state |
| `AEAD_ERR_INVALID_ARG` | `len_known = 0` passed for CCM/GCM-SIV |
| `AEAD_ERR_NOT_SUPPORTED` | streaming init called on SIV/GCM-SIV |
| decryption succeeds but plaintext is wrong | tentative output was consumed before `final` |

---

## See also

- [`aead_aead.h`](../api/aead_aead.en.md) — full reference for every streaming function
- [security.en.md](security.en.md) — the two-pass recipe and failure semantics
- `docs/snippets/snippet_streaming.c` / `snippet_cpp_streaming.cpp` — compilable examples
