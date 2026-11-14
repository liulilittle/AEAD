# SP401 — `aead_backend_is_poison` 调用方覆盖审查

## 背景

SP400 候选——`aead_backend_is_poison` 的调用方覆盖。

## 一、排查结论

- **定义**（`src/core/aead_api_internal.h:30-33`，inline）：
  `(unsigned)backend == AEAD_POISON_BACKEND_ID (0xFF)` → 1/0；
- **常量**（`:27`）：`AEAD_POISON_BACKEND_ID = 0xFFu`（表外哨兵）；
- **调用方**（12 处）：
  - `aead_block_api.c:66`——block 加解密分派路径；
  - `aead_chacha20.c:389`、`aead_poly1305.c:275,355`、
    `aead_xts.c:124,160,413,621`、`aead_ccp.c:344`——模式层；
  - `aead_mac_api.c:142,227`——MAC 路径；
  - `aead_api_internal.h:76`——`aead_poison_check` 内联封装；
- **结论**：**无缺陷**——poison 检查覆盖全部 dispatch 路径。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `AEAD_BACKEND_AUTO` 与 poison 的交互（SP371 已确认 env 语义）；
- 未验证 `aead_poison_check` 的全部调用方（SP369 已确认钩子）。
