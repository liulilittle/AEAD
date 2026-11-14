# SP272 — 公共头文件自包含性门禁

## 背景

SP271 收尾候选：审计**公共头文件能否独立编译**——每个 `include/aead/*.h`
必须自带所需的一切，而不是依赖包含顺序。

## 一、清点

- 公共头文件：**33** 个。
- **自包含性三项检查全部通过**：
  1. **C99 独立编译**（`-std=c99 -Wall -Wextra -Werror -c`）；
  2. **C++11 独立编译**（头文件是 C/C++ 契约）；
  3. **双重包含安全**（include guard 真的阻止重复定义）。

## 二、新门禁

`scripts/check-header-self-containment.sh`：每个头写一个独立 TU，用
`-Werror` 编译——**只靠 guard 不够**，头文件必须拉入它用到的全部定义。

结果：**`RESULT: PASS -- every public header is self-contained (C99, C++11, double-include)`**。

## 三、两处门禁缺陷（自测驱动修正）

1. **`cd "$(dirname "$0")/.."` 强制回到真树**——自测在夹具目录里运行，
   门禁却始终审计**真树**（33 个），夹具根本没被测。**修法**：加 `ROOT`
   参数覆盖（`ROOT="${1:-$(pwd)}"`）。
2. **`-Iinclude` 相对 CWD 解析**——夹具目录下找不到 `include/`，
   `good.h` 也编译失败。**修法**：改 `-I"$ROOT/include"`。

## 四、自测与变异

自测（`.opencode/tmp/sp272_selftest.sh`）**四个夹具各自断言退出码**：
`good.h` PASS / `noguard.h`（仅双重包含 FAIL）/ `cpponly.h`（仅 C++ FAIL）/
`uses_other.h`（仅 C99 FAIL）。

**一处自测缺陷修正（关键）**：初版自测只**打印**门禁输出、不检查退出码
→ 变异 A/B **全部 SURVIVED**（夹具正确触发 FAIL，但自测仍 rc=0）。
改为 `expect()` 断言 PASS/FAIL + **具体检查名**后：

| 变异 | 结果 |
|---|---|
| A：禁用 C++ 检查 | **KILLED**（夹具 `cpponly` 不再 FAIL） |
| B：禁用双重包含检查 | **KILLED**（夹具 `noguard` 不再 FAIL） |
| 还原后 | selftest rc=0 |

**另一处自测缺陷**：`cpponly.h` 初版用 `void *` 返回（C++ 合法）→ 不触发；
改为**隐式 `void*` → `int*` 转换**（C 合法、C++ 非法）后才真正触发 C++ 检查。

## 五、C0

本轮**无 C 代码改动**（新增 shell 门禁），编译门不适用。
自包含性门禁 PASS；其余十五个门禁全部 rc=0。

## 未验证

- 只用 `gcc`/`g++`；clang 的自包含性未测（不同编译器对隐式转换的宽容度
  可能不同）；
- 未测 C11/C++17 模式；
- 未测头文件作为**最后一个**包含项（只测了独立包含与双重包含）；
- `-Werror` 会捕获警告，但**链接期**问题（如 `static inline` 未使用）
  不在自包含性范围内。
