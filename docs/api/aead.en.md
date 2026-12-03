# `aead.h` — umbrella header, algorithm registry, C++ RAII contract

English | [简体中文](aead.zh.md)

---

## Functions and constants

Including this header pulls in **every** public declaration. A translation unit
that needs one algorithm may include the narrow header instead; all narrow
headers are self-contained.

### Include graph (acyclic; `aead_common.h` has no dependencies)

```
aead.h
 +-- aead_common.h          (no dependencies)
 +-- aead_version.h    -> aead_common.h
 +-- aead_cpu.h        -> aead_common.h
 +-- aead_aes.h        -> aead_common.h
 +-- aead_sm4.h        -> aead_common.h
 +-- aead_chacha20.h   -> aead_common.h
 +-- aead_poly1305.h   -> aead_common.h
 +-- aead_modes.h      -> aead_common.h
 +-- aead_aead.h       -> aead_common.h, aead_cpu.h, aead_modes.h
 +-- aead_kdf.h        -> aead_common.h
```

**Note**: `aead.h` does **not** include `aead_digest.h`, `aead_pq.h` or
`aead_pq_sig.h`. Those three are additive headers and must be included
explicitly.

---

## Library lifecycle

### `aead_init`

```c
aead_status aead_init(void);
```

| Item | Description |
| --- | --- |
| Parameters | none |
| Returns | `AEAD_OK`, or `AEAD_ERR_INTERNAL` when a backend self-test fails |
| Errors | `AEAD_ERR_INTERNAL` |
| Thread safety | yes. Idempotent, may be called concurrently |
| Constant time | not applicable |

**Calling this is never required**: every entry point initialises the backend
dispatcher lazily. It exists so a caller can pay the CPUID cost at a
deterministic point and observe a self-test failure before any key is handled.

### `aead_selftest_all`

```c
aead_status aead_selftest_all(void);
```

| Item | Description |
| --- | --- |
| Parameters | none |
| Returns | `AEAD_OK` when the built-in KATs of every compiled backend the CPU supports all pass |
| Errors | `AEAD_ERR_INTERNAL` (a backend KAT mismatch) |
| Thread safety | yes |
| Constant time | not applicable |

---

## Algorithm registry

### Registry flags

| Value | Name | Meaning |
| --- | --- | --- |
| `0x01` | `AEAD_ALG_AEAD` | AEAD construction |
| `0x02` | `AEAD_ALG_ONE_SHOT` | one-shot API available |
| `0x04` | `AEAD_ALG_STREAMING` | streaming API available |
| `0x08` | `AEAD_ALG_IN_PLACE` | exact in-place supported |
| `0x10` | `AEAD_ALG_VAR_TAG` | tag length selectable |
| `0x20` | `AEAD_ALG_VAR_NONCE` | nonce length selectable |
| `0x40` | `AEAD_ALG_SIMD` | has a SIMD backend |
| `0x80` | `AEAD_ALG_DETERMINISTIC` | SIV family: no nonce needed |
| `0x100` | `AEAD_ALG_TWO_KEY` | needs an `aead_siv_key` |
| `0x200` | `AEAD_ALG_RAW_KEY` | needs a raw 32-byte key |

### `aead_alg_info`

```c
typedef struct aead_alg_info {
    aead_cipher cipher;
    aead_mode   mode;
    const char *name;
    size_t      key_len;
    size_t      iv_len;         /* preferred nonce length; 0 if none        */
    size_t      block_len;      /* 16, 64, or 1 for stream constructions    */
    size_t      tag_len;        /* preferred tag length; 0 if not an AEAD   */
    uint32_t    flags;
} aead_alg_info;
```

All pointers refer to static storage and never need freeing.

### `aead_alg_count`

```c
size_t aead_alg_count(void);
```

| Item | Description |
| --- | --- |
| Returns | number of registered (cipher, mode) pairs; fixed for a given build |
| Errors | none |
| Thread safety | yes |
| Constant time | yes |

### `aead_alg_get`

```c
aead_status aead_alg_get(size_t index, aead_alg_info *info);
```

| Item | Description |
| --- | --- |
| Parameters | `index` — `0 .. aead_alg_count()-1`; `info` — output |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG` (index out of range) |
| Thread safety | yes |
| Constant time | yes |

**The registry order is append-only within a major version**, so an index
obtained from `aead_alg_get()` keeps its meaning across MINOR releases. That is
what makes index-based enumeration safe where a plain enum would not be.

### `aead_alg_find`

```c
aead_status aead_alg_find(const char *name, aead_alg_info *info);
```

| Item | Description |
| --- | --- |
| Parameters | `name` — case-insensitive; accepts the spellings in `aead_alg_info.name` plus `"AES128-GCM"`, `"AES-128/GCM"`, `"chacha20-poly1305"`; `info` — output |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_NOT_SUPPORTED` (no such name) |
| Thread safety | yes |
| Constant time | no (name lookup; names are not secret) |

---

## C++ RAII contract

The C API is the contract. These wrappers add **no linkage requirement** and
exist so that C++ callers get correct zeroisation on **every** exit path.

| # | Statement |
| --- | --- |
| R1 | **Ownership**. A wrapper owns exactly one context by value and destroys it with the matching `aead_*_clear()`, never by freeing. No allocation ever occurs. |
| R2 | **Move-only**. Move-constructible and move-assignable, non-copyable. A move transfers the bytes and **zeroises the source**, so a moved-from object is safe to destroy and safe to re-initialise. |
| R3 | **No exceptions**. No wrapper throws. Init returns `aead_status` and must be checked. A default-constructed wrapper is "not initialised": its context is all zero, so every operation returns `AEAD_ERR_STATE` (block operations return `AEAD_ERR_CTX_CORRUPT`, because the magic does not match). |
| R4 | **Wipe on destruction**. The destructor calls `clear()` and **then** zeroises the raw bytes with a volatile loop: defence in depth against a single `clear()` bug, and cheaper than the schedule it protects. |
| R5 | **Threading**. Concurrent use of one object is not safe. Distinct objects on distinct threads are safe. Sharing a `const` key context is safe because every one-shot operation is const and writes only stack-local state (invariant I8). |
| R6 | **ABI**. A wrapper embeds the context by value, so it must not cross an ABI change. `aead_check_abi()` at startup is the guard. |
| R7 | **Zero overhead is proven at compile time**: a `static_assert` in this header checks `sizeof(wrapper) == AEAD_*_BYTES` for every wrapper. |

### `aead::ctx_owner` and the type aliases

```cpp
namespace aead {
inline void wipe(void *p, std::size_t len) noexcept;

template <typename Ctx, void (*Clear)(Ctx *), std::size_t Bytes>
class ctx_owner {
public:
    ctx_owner() noexcept;
    ~ctx_owner() noexcept;
    ctx_owner(ctx_owner &&other) noexcept;
    ctx_owner &operator=(ctx_owner &&other) noexcept;
    Ctx *get() noexcept;
    const Ctx *get() const noexcept;
    Ctx &operator*() noexcept;
    const Ctx &operator*() const noexcept;
    void reset() noexcept;
};

typedef ctx_owner<aead_key, aead_key_clear, AEAD_KEY_BYTES> key;
typedef ctx_owner<aead_siv_key, aead_siv_key_clear, AEAD_SIV_KEY_BYTES> siv_key;
typedef ctx_owner<aead_stream_ctx, aead_stream_clear, AEAD_STREAM_CTX_BYTES> mode_stream;
typedef ctx_owner<aead_xts_ctx, aead_xts_clear, AEAD_XTS_CTX_BYTES> xts;
typedef ctx_owner<aead_cmac_ctx, aead_cmac_clear, AEAD_CMAC_CTX_BYTES> cmac;
typedef ctx_owner<aead_ghash_ctx, aead_ghash_clear, AEAD_GHASH_CTX_BYTES> ghash;
typedef ctx_owner<aead_polyval_ctx, aead_polyval_clear, AEAD_POLYVAL_CTX_BYTES> polyval;
typedef ctx_owner<aead_chacha20_ctx, aead_chacha20_clear, AEAD_CHACHA20_CTX_BYTES> chacha20;
typedef ctx_owner<aead_poly1305_ctx, aead_poly1305_clear, AEAD_POLY1305_CTX_BYTES> poly1305;
typedef ctx_owner<aead_gcm_stream, aead_gcm_stream_clear, AEAD_GCM_STREAM_BYTES> gcm_stream;
typedef ctx_owner<aead_ccm_stream, aead_ccm_stream_clear, AEAD_CCM_STREAM_BYTES> ccm_stream;
typedef ctx_owner<aead_eax_stream, aead_eax_stream_clear, AEAD_EAX_STREAM_BYTES> eax_stream;
typedef ctx_owner<aead_ocb_stream, aead_ocb_stream_clear, AEAD_OCB_STREAM_BYTES> ocb_stream;
typedef ctx_owner<aead_ccp_stream, aead_chacha20_poly1305_stream_clear, AEAD_CCP_STREAM_BYTES> ccp_stream;
typedef ctx_owner<aead_sha256_ctx, aead_sha256_clear, AEAD_SHA256_CTX_BYTES> sha256;
typedef ctx_owner<aead_hmac_sha256_ctx, aead_hmac_sha256_clear, AEAD_HMAC_SHA256_CTX_BYTES> hmac_sha256;
typedef ctx_owner<aead_hkdf_sha256_ctx, aead_hkdf_sha256_expand_clear, AEAD_HKDF_SHA256_CTX_BYTES> hkdf_sha256;
}
```

| Item | Description |
| --- | --- |
| `get()` / `operator*` | pointer / reference to the underlying C context |
| `reset()` | wipe and return to the "not initialised" state. Idempotent |
| Errors | none (these are RAII containers, not status-returning functions) |
| Thread safety | see R5 |
| Constant time | the destructor's wipe is constant time |

`aead.hpp` adds `aead::aead_cipher`, `aead::aead_stream`, `aead::hash`,
`aead::shake`, `aead::mac`, `aead::kdf`, `aead::mlkem`, `aead::mldsa`,
`aead::cpu`, `aead::backend` and `aead::error` on top of this.
See [guide/quickstart.en.md](../guide/quickstart.en.md).

---

## See also

- [`aead_common.h`](aead_common.en.md) — core types and status codes
- [`aead_version.h`](aead_version.en.md) — version and ABI check
