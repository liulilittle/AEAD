# SP387 — `aead_memxor` 定位与调用点/契约复核

## 背景

SP386 同族候选——`aead_memxor` 定位与调用点契约。

## 一、排查结论

- **定义**（`src/core/aead_core.c:177-187`）：NULL 守卫先于循环；
  逐字节 `dst[i] ^= src[i]`；
- **调用点**：`src/` **0 处**（`aead_core.c:177` 为定义本身）；
- **测试引用**：`tests/soft/test_core_utils.c:260-273`——5 处
  （正常 XOR、`dst==src` 自异或、NULL/NULL+0、dst+NULL、NULL+src）；
- **公开 API**：`include/aead/aead_common.h:436` `AEAD_API void
  aead_memxor(...)`——**公开导出**；
- **文档**：`docs/api/aead_common.{en,zh}.md` 有条目；
- **结论**：**无缺陷**——公开 API，非死代码（SP354 已记 `src/` 无调用）。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证自异或 `dst==src` 的语义（`x^x=0` 逐字节，测试覆盖）；
- 未验证头文件声明的"dst 与 src 不得重叠"契约是否有文档背书（memory.md
  记为非重叠要求）。
