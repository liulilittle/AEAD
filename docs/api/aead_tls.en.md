# `aead_tls.h` — TLS cipher-suite registry and record protection

English | [简体中文](aead_tls.zh.md)

---

## Functions and constants

Two independent pieces:

1. **A generated registry of all 356 IANA-registered TLS cipher suites**, with
   per-suite normative status and a machine-checkable profile predicate.
2. **Record protection** for TLS 1.3, TLS 1.2 AEAD, TLS 1.2/1.1/1.0 CBC+HMAC and
   SSL 3.0.

The registry is generated from IANA's `tls-parameters-4.csv` (source SHA-256 and
generator are recorded in `aead_tls_suites.inc`). The record layer's expected
values were checked against an independent oracle written from RFC text, not
against any existing TLS implementation.

Standards baseline: **RFC 9846 (2026-07) obsoletes RFC 8446 and RFC 5246**;
**RFC 10015 (2026-07)** deprecates TLS 1.2 static RSA and non-ephemeral FFDH;
**RFC 8996** retires TLS 1.0/1.1; **RFC 7465** forbids RC4.

---

## Version and content-type constants

| Macro | Value |
| --- | --- |
| `AEAD_TLS_VERSION_SSL3_0` | 0x0300 |
| `AEAD_TLS_VERSION_TLS1_0` | 0x0301 |
| `AEAD_TLS_VERSION_TLS1_1` | 0x0302 |
| `AEAD_TLS_VERSION_TLS1_2` | 0x0303 |
| `AEAD_TLS_VERSION_TLS1_3` | 0x0304 |
| `AEAD_TLS_CT_CHANGE_CIPHER_SPEC` | 20 |
| `AEAD_TLS_CT_ALERT` | 21 |
| `AEAD_TLS_CT_HANDSHAKE` | 22 |
| `AEAD_TLS_CT_APPLICATION_DATA` | 23 |
| `AEAD_TLS_MAX_FRAGMENT` | 16384 |
| `AEAD_TLS_MAX_RECORD_BODY` | 16384 + 128 |

**The TLS 1.3 record on the wire uses `legacy_record_version = 0x0303`, not
0x0304** (RFC 9846 §5.1). `AEAD_TLS_VERSION_TLS1_3` (0x0304) is the *protocol*
version you pass to `aead_tls_record_init`; the 0x0303 value is what appears in
the AAD and in the five-byte header. Passing 0x0304 in the header makes the AAD
authenticate a header that a real peer never sends: the ciphertext still matches
and only the tag differs.

---

## Registry accessors

```c
size_t aead_tls_suite_count(void);
const aead_tls_suite_info *aead_tls_suite_at(size_t index);
const aead_tls_suite_info *aead_tls_suite_find(uint16_t id);
int     aead_tls_suite_is_aead (const aead_tls_suite_info *s);
int     aead_tls_suite_is_tls13(const aead_tls_suite_info *s);
int     aead_tls_suite_is_scsv (const aead_tls_suite_info *s);
uint8_t aead_tls_suite_tag_len   (const aead_tls_suite_info *s);
uint8_t aead_tls_suite_nonce_len (const aead_tls_suite_info *s);
```

| Function | Behaviour |
| --- | --- |
| `aead_tls_suite_count` | number of concrete suites; never 0 |
| `aead_tls_suite_at` | row by index in `[0, count)`, `NULL` out of range |
| `aead_tls_suite_find` | row by two-byte wire id, `NULL` if IANA has not assigned it |
| `..._is_aead/_is_tls13/_is_scsv` | predicates; `NULL` yields 0 |
| `..._tag_len/_nonce_len` | AEAD tag length / nonce length in bytes |

### `aead_tls_suite_info`

| Field | Meaning |
| --- | --- |
| `id` | two-byte wire value |
| `name` | IANA registered name (never `NULL`) |
| `kex`, `cipher`, `mac` | parsed key-exchange / bulk-cipher / MAC families |
| `key_len` | bulk key bytes (0 = no encryption) |
| `tag_len` | AEAD tag or HMAC output length |
| `block_len` | 1 for stream/AEAD |
| `fixed_iv_len` | TLS 1.3: full IV; TLS 1.2 AEAD: 4-byte salt; CBC: IV |
| `explicit_len` | TLS 1.2 AEAD: bytes carried in the record |
| `is_aead`, `is_stream`, `is_tls13` | classification flags |
| `recommended`, `dtls_ok` | IANA "Recommended" / "DTLS-OK" |

Treat every row as read-only; it points into static storage.

### TLS 1.3 membership is an explicit id set

`is_tls13` is decided by an explicit set
`{0x1301-0x1307, 0x00C6, 0x00C7, 0x006E-0x0071}`, **not** by the shape of the
name. Name shape would wrongly admit RFC 9150's `TLS_SHA256_SHA256` and the SCSV
values.

---

## `aead_tls_suite_status`

```c
aead_tls_status aead_tls_suite_status(const aead_tls_suite_info *s,
                                      const char **reason);
```

Returns `AEAD_TLS_STATUS_OK`, `_DEPRECATED`, `_DISCOURAGED`, `_NOT_A_CIPHER` or
`_UNASSIGNED`, and optionally writes an RFC-citing reason string. `reason` may be
`NULL`.

The rules, each traceable to a document:

| Rule | Status |
| --- | --- |
| RFC 7465: any RC4 suite | DEPRECATED (MUST NOT) |
| RFC 8996: TLS 1.0/1.1-only suites | DEPRECATED |
| RFC 10015: TLS 1.2 static RSA kex | DEPRECATED (MUST NOT offer) |
| RFC 10015: TLS 1.2 non-ephemeral FFDH | DEPRECATED (MUST NOT offer) |
| RFC 10015: TLS 1.2 static ECDH | DISCOURAGED |
| RFC 10015: TLS 1.2 ephemeral FFDH | DISCOURAGED |
| RFC 9150: `TLS_SHA256_SHA256` / `_SHA384_SHA384` | DEPRECATED (integrity only) |
| NULL-encryption suites | DEPRECATED |
| 3DES / DES / RC2 / IDEA / export-grade | DEPRECATED |
| SCSV signalling values | NOT_A_CIPHER |
| everything else | OK (deliberately silent when unclassifiable) |

---

## `aead_tls_suite_meets_tctp_profile`

```c
int aead_tls_suite_meets_tctp_profile(const aead_tls_suite_info *s);
```

Returns 1 when the suite satisfies the TLS 1.2 profile the `F:\tctp` project
mandates: **ECDHE key exchange and an AEAD cipher** (GCM or
ChaCha20-Poly1305), no CBC, no RC4, no 3DES, no static RSA, no finite-field DH.
This makes the constraint machine-checkable rather than a review comment.

For a build whose profile is "P-256/X25519 + AES-GCM + ChaCha20-Poly1305", the
qualifying TLS 1.2 suites are `0xC02F`, `0xC030`, `0xC02B`, `0xCCA8`, and TLS 1.3
`0x1301`.

---

## Record-layer keying material

```c
typedef struct aead_tls_record_keys {
    const uint8_t *key;      size_t key_len;
    const uint8_t *iv;       size_t iv_len;
    const uint8_t *mac_key;  size_t mac_key_len;
} aead_tls_record_keys;
```

| Field | TLS 1.3 | TLS 1.2 AEAD | TLS 1.2 / 1.1 / 1.0 / SSL 3.0 CBC |
| --- | --- | --- | --- |
| `key` | traffic key | traffic key | bulk key |
| `iv` | per-direction IV (`fixed_iv_len`) | 4-byte salt | initial IV (`block_len`) |
| `mac_key` | unused | unused | HMAC key (`mac_key_len`) |

---

## Record context

```c
#define AEAD_TLS_RECORD_CTX_BYTES 640u
#define AEAD_TLS_RECORD_CTX_ALIGN 64u

typedef struct aead_tls_record_ctx {
    AEAD_ALIGN(AEAD_TLS_RECORD_CTX_ALIGN) uint8_t opaque[AEAD_TLS_RECORD_CTX_BYTES];
} aead_tls_record_ctx;
```

640 bytes = the 384-byte expanded AEAD schedule (first member, 64-byte aligned)
plus raw key/IV/MAC material and scalars. A compile-time assertion keeps the
internal state inside this size.

---

## `aead_tls_record_init`

```c
aead_status aead_tls_record_init(aead_tls_record_ctx *ctx,
                                 uint16_t version,
                                 const aead_tls_suite_info *suite,
                                 const aead_tls_record_keys *keys,
                                 uint64_t initial_seq);
```

| Item | Description |
| --- | --- |
| Parameters | `version` — `AEAD_TLS_VERSION_*` selecting the record format; `suite` — registry row; `keys` — see table above |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_INVALID_ARG` (version out of range, or a bulk cipher this build cannot drive), `AEAD_ERR_KEY_LEN`, `AEAD_ERR_NOT_SUPPORTED` |
| Constant time | key setup only; no timing varies with the key |

**Supported bulk ciphers in the record layer**: AES-128/256 (GCM, CCM, CBC),
ChaCha20-Poly1305, SM4 (GCM, CCM). Suites whose bulk cipher the record layer
cannot drive (DES, 3DES, Camellia, ARIA, SEED, RC2, IDEA) are present in the
registry but return `AEAD_ERR_NOT_SUPPORTED` from `record_init`; the primitive
functions in their own headers remain usable.

---

## `aead_tls_record_seal`

```c
aead_status aead_tls_record_seal(const aead_tls_record_ctx *ctx,
                                 uint64_t seq,
                                 uint8_t content_type,
                                 const uint8_t *aad_header, size_t aad_header_len,
                                 const uint8_t *plaintext, size_t plaintext_len,
                                 uint8_t *out, size_t out_cap,
                                 size_t *out_len);
```

| Item | Description |
| --- | --- |
| `content_type` | an `AEAD_TLS_CT_*` value |
| `aad_header` | the five-byte TLS record header; the caller owns it because the body length is unknown until protection completes |
| `out` | full protected record **body** (everything after the header) |
| `out_cap` | at least `aead_tls_record_seal_bound(suite, plaintext_len)` |
| `seq` | record sequence number; the context does not own it |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_LENGTH_LIMIT`, `AEAD_ERR_STATE` |

The AAD is built internally from `seq`, `content_type`, the header's version, and
the **plaintext** length. This matters because a caller cannot know the
ciphertext length before encrypting, and because the content type must come from
the `content_type` parameter, not from whatever the caller put in the header
buffer.

For **TLS 1.3** the inner plaintext is built here as `content || type || zeros`
with zero padding; the outer record type in the header is always
`application_data` (23). The body therefore grows by 1 plus the tag, not by the
real content type's value.

For **TLS 1.2 ChaCha20-Poly1305** the nonce is the 4-byte salt from `keys->iv`
plus an 8-byte explicit nonce carried in the record, the same shape as AES-GCM.

---

## `aead_tls_record_open`

```c
aead_status aead_tls_record_open(const aead_tls_record_ctx *ctx,
                                 uint64_t seq,
                                 const uint8_t *aad_header, size_t aad_header_len,
                                 const uint8_t *body, size_t body_len,
                                 uint8_t *out, size_t out_cap,
                                 size_t *out_len, uint8_t *out_type);
```

| Item | Description |
| --- | --- |
| `body`, `body_len` | the protected record body (after the header) |
| `out_type` | recovered content type; from the TLS 1.3 inner plaintext, else the header type |
| Returns | `AEAD_OK` |
| Errors | `AEAD_ERR_NULL_PTR`, `AEAD_ERR_BUFFER_TOO_SMALL`, `AEAD_ERR_LENGTH_LIMIT`, `AEAD_ERR_AUTH_FAILED`, `AEAD_ERR_STATE` |

**Authentication failure and padding failure are indistinguishable.**
`AEAD_ERR_AUTH_FAILED` is returned for both, every failure path performs the same
work, and there is deliberately no separate "bad padding" status, so a caller
cannot build a padding oracle.

SSL 3.0 is the exception that must be understood: it has **no explicit
per-record IV** and defines only the last padding byte (RFC 6101 §5.2.3.2). That
is the structural cause of POODLE, and it is why TLS 1.0/SSL 3.0 must not be
used. The record layer implements it faithfully for interop, not as an
endorsement.

---

## `aead_tls_record_seal_bound`

```c
size_t aead_tls_record_seal_bound(const aead_tls_suite_info *suite,
                                  size_t plaintext_len);
```

Worst-case protected-body length. **Never underestimates**, so a caller that
allocates this much can always seal. It may overestimate: for AES-128-CBC-SHA
with a 16384-byte fragment it returns 16437 while `seal` writes 16432.

Use the `out_len` from `seal`, **not** this bound, when calling `open`. Passing
the bound to `open` hands the decoder bytes that are not part of the record.

Returns 0 when `suite` is `NULL` or the length would overflow.

---

## `aead_tls_record_clear`

```c
void aead_tls_record_clear(aead_tls_record_ctx *ctx);
```

Zeroises the context. Idempotent; safe on an already-cleared context.

---

## See also

- [`aead_tls_handshake.h`](aead_tls_handshake.en.md) — L2 handshake state machine
  (message order, Transcript-Hash, Finished, key schedule), transport independent
- [`aead_kdf.h`](aead_kdf.en.md) — TLS PRF, key schedule, Finished and exporters
