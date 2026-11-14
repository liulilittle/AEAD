# `aead_version.h` — version, ABI revision, feature bits

English | [简体中文](aead_version.zh.md)

---

## Macros

| Macro | Value | Meaning |
| --- | --- | --- |
| `AEAD_VERSION_MAJOR` | 1 | major version |
| `AEAD_VERSION_MINOR` | 0 | minor version |
| `AEAD_VERSION_PATCH` | 0 | patch level |
| `AEAD_VERSION_STRING` | `"1.0.0"` | version string |
| `AEAD_ABI_VERSION` | 1 | **bumped only on a binary-incompatible change** |
| `AEAD_VERSION_MAKE(maj,min,pat)` | — | pack into a `uint32_t` |
| `AEAD_VERSION_NUMBER` | `0x010000` | packed version number |

`AEAD_ABI_VERSION` is bumped only when a context size shrinks, an enum value
changes meaning, a struct layout changes, or a signature changes. Every context
records the value in its header, so a mismatch is `AEAD_ERR_ABI_MISMATCH`
instead of memory corruption.

---

## `aead_version_string`

```c
const char *aead_version_string(void);
```

| Item | Description |
| --- | --- |
| Parameters | none |
| Returns | **Never NULL**, e.g. `"1.0.0"`. Static storage |
| Errors | none |
| Thread safety | yes |
| Constant time | not applicable |

## `aead_version_number`

```c
uint32_t aead_version_number(void);
```

| Item | Description |
| --- | --- |
| Returns | `AEAD_VERSION_NUMBER` of the linked library |
| Errors | none |
| Thread safety | yes |
| Constant time | yes |

## `aead_abi_version`

```c
uint32_t aead_abi_version(void);
```

| Item | Description |
| --- | --- |
| Returns | `AEAD_ABI_VERSION` of the linked library |
| Errors | none |
| Thread safety | yes |
| Constant time | yes |

## `aead_check_abi`

```c
aead_status aead_check_abi(void);
```

| Item | Description |
| --- | --- |
| Parameters | none |
| Returns | `AEAD_OK` when the runtime ABI revision equals `AEAD_ABI_VERSION` and every published `AEAD_*_BYTES` the header knows about equals the library's own table |
| Errors | only `AEAD_ERR_ABI_MISMATCH`; **never anything else** |
| Thread safety | yes |
| Constant time | yes |

**Call it once in `main()`, before allocating any context.** It is the only way
to detect a header/library version mismatch; without it that class of error
surfaces as memory corruption.

---

## Feature bits

Bits for `aead_features()`. A bit means "this build contains the capability";
**availability on this CPU is a separate question** answered by
`aead_cpu_has()` / `aead_backend_available()`.

| Value | Name |
| --- | --- |
| `0x00000001` | `AEAD_FEATURE_AES` |
| `0x00000002` | `AEAD_FEATURE_SM4` |
| `0x00000004` | `AEAD_FEATURE_CHACHA20` |
| `0x00000008` | `AEAD_FEATURE_XTS` |
| `0x00000010` | `AEAD_FEATURE_GCM` |
| `0x00000020` | `AEAD_FEATURE_CCM` |
| `0x00000040` | `AEAD_FEATURE_EAX` |
| `0x00000080` | `AEAD_FEATURE_OCB` |
| `0x00000100` | `AEAD_FEATURE_SIV` |
| `0x00000200` | `AEAD_FEATURE_GCM_SIV` |
| `0x00000400` | `AEAD_FEATURE_SHA256` |
| `0x00000800` | `AEAD_FEATURE_HKDF` |
| `0x00001000` | `AEAD_FEATURE_SIMD` |

## `aead_features`

```c
uint32_t aead_features(void);
```

| Item | Description |
| --- | --- |
| Returns | capability mask this build provides. **Unknown bits must be ignored** |
| Errors | none |
| Thread safety | yes |
| Constant time | yes |

---

## See also

- [`aead_common.h`](aead_common.en.md) — status codes and contexts
- [`aead_cpu.h`](aead_cpu.en.md) — CPU capabilities and backend selection
