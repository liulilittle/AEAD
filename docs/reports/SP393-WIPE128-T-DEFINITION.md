# SP393 — `aead_wipe128_t` 定义与 `aead_secure_zero` 用法确认

## 背景

SP385/SP392 未验证项——`aead_wipe128_t` 的定义位置与使用。

## 一、排查结论

- **定义**（`src/core/aead_core.c:77-80`）：
  ```c
  #if defined(__SIZEOF_INT128__) && (__SIZEOF_INT128__ == 16)
  __extension__ typedef unsigned __int128 aead_wipe128_t;
  #endif
  ```
  ——仅 128 位类型可用时定义；
- **使用**（`:111-127`）：`volatile aead_wipe128_t *q` 16 字节对齐
  批量清零；`#else`（`:128-145`）用 `volatile uint64_t` 8 字节批量；
- **对齐头/尾**：两侧字节循环（`:115-119` / `:146-150`）保证任意
  长度/对齐下"恰好写 len 字节"；
- **公开性**：**非公开 API**（仅 `aead_core.c` 内部）；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `__SIZEOF_INT128__` 在 MSVC/32 位目标下的实际取值（注释断言
  MSVC 与 32 位走 `#else`）；
- 未验证 16 字节 volatile 存储在 AArch64 的 `stp` 生成（注释断言）。
