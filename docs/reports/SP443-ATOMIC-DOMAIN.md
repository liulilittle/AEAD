# SP443 — `aead_atomic_*` 域审查

## 背景

SP442 候选——atomic 域函数。

## 一、排查结论

- **`aead_atomic_load_u32`**（`src/core/aead_atomic.h`）：
  - GNU: `__atomic_load_n(p, __ATOMIC_ACQUIRE)`；
  - MSVC: `_InterlockedCompareExchange(p, 0, 0)`（全屏障）；
  - plain: `*p`；
- **`aead_atomic_store_u32`**：
  - GNU: `__atomic_store_n(p, v, __ATOMIC_RELEASE)`；
  - MSVC: `_InterlockedExchange(p, v)`（全屏障）；
  - plain: `*p = v`；
- **`aead_atomic_cas_u32`**：
  - GNU: `__atomic_compare_exchange_n(ACQ_REL, ACQUIRE)`；
  - MSVC: `_InterlockedCompareExchange(p, v, want) == want`；
  - plain: 显式检查；
  - 返回 1=成功，0=失败；
- **调用方**：5 文件（cpu/init/digest_api/pq_backend/s390x_cpacf），
  load 23 / store 18 / cas 7；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 MSVC 路径（本环境为 GNU）；
- 未验证 `AEAD_SINGLE_THREADED` 的 plain 路径并发语义；
- 未验证 64 位计数器（`aead_backend_hooks.c` 的 `_InterlockedIncrement64`）。
