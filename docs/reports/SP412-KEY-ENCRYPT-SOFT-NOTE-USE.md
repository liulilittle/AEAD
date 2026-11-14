# SP412 — `aead_key_encrypt_block` 的 soft 回退 `note_use` 计数语义审查

## 背景

SP411 候选——soft 回退的 `note_use` 计数语义。

## 一、排查结论

- **`aead_key_encrypt_block`**（`src/core/aead_key.c:68-92`）：
  - SM4 路径：ops NULL → `aead_sm4_encrypt_block_soft` +
    `note_use(AEAD_BACKEND_SOFT)`（`:82`）；
  - AES 路径：ops NULL → `aead_aes_encrypt_block_soft` +
    `note_use(AEAD_BACKEND_SOFT)`（`:90`）；
- **`note_use`**（`src/core/aead_backend_hooks.c:40-63`）：
  - 计数表 `g_use_counts[AEAD_BACKEND_COUNT]`；
  - `id >= COUNT` → 钳制到 AUTO（index 0）；
  - `AEAD_BACKEND_SOFT`（index 1）→ `g_use_counts[1]`；
  - 原子递增（`__ATOMIC_RELAXED` / `_InterlockedIncrement64`）；
- **契约**（`:23-28`）："portable kernels not instrumented"指 soft
  内核内部与 AEAD 构造层；此处的 `note_use(SOFT)` 是**显式回退记录**
  （dispatch 点），符合 SCOPE；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `g_use_counts[SOFT]` 的测试断言（SP370 已确认 6 类原语
  插桩）；
- 未验证 `AEAD_SINGLE_THREADED` 下的非原子递增路径（单线程安全）。
