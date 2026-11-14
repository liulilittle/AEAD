# SP266 — 函数式宏移位安全：`AEAD_CCM_MAX_BYTES_FOR_L` 的未定义行为

## 背景

SP265 发现 `AEAD_ROUND16/64` 的**位置不当**——本轮扩展到**函数式宏的安全性**。

## 一、清点

- 头文件函数式宏（`#define NAME(args)`）：**3** 个
  （`AEAD_CCM_MAX_BYTES_FOR_L`、`AEAD_VERSION_MAKE`、`AEAD_STATIC_ASSERT`）。
- 三者**都在文档中有记录**（`docs/api/aead_aead.*`、`aead_version.*`、
  `PORTABILITY.md`）。

## 二、真实缺陷：`AEAD_CCM_MAX_BYTES_FOR_L` 的未定义行为

```c
#define AEAD_CCM_MAX_BYTES_FOR_L(L) \
    ((~(uint64_t)0) >> (64u - 8u * (unsigned)(L)))
```

**RFC 3610**：长度字段为 L 字节（L ∈ 2..8），最大消息长度为 `2^(8L) - 1`。
公式对 L=2..8 **正确**（实测 65535 / 16777215 / … / 2^64-1 全部匹配）。

**但 L 超出 2..8 时**：
- `L=0` → 移位量 64 → **C 未定义行为**（移位量 ≥ 类型宽度）；
- `L=9` → 移位量 `64-72 = -8` → **负移位** → 未定义行为。

**实测（gcc -O2）**：`L=0` → `UINT64_MAX`（静默错误）；**`L=9` → `255`**
（应为 2^72-1 或拒绝——**静默给出错误的界**，调用方若用它做缓冲区
尺寸检查会严重低估）。

**修法**（`include/aead/aead_aead.h:750`）：加范围守卫，越界折叠为
`UINT64_MAX`（"不比类型更紧的界"）：

```c
#define AEAD_CCM_MAX_BYTES_FOR_L(L) \
    (((unsigned)(L) >= 2u && (unsigned)(L) <= 8u) \
         ? ((~(uint64_t)0) >> (64u - 8u * (unsigned)(L))) \
         : (~(uint64_t)0))
```

**实测修复后**：L=0/1/9/10 → `UINT64_MAX`；L=2..8 **不变**（65535 / … / 2^64-1）。

**C0**：`cmake --build build-deliver` 零错误；ctest **124/124 通过**
（`perf_floor_headroom` 再次红是重建后**陈旧测量记录**，重跑
`perf-floor-gate.sh` 后 PASS，非回归）。

## 三、新门禁

`scripts/check-macro-shifts.py`：
- 解析所有**函数式宏**（跨行 `\` 续行）；
- 匹配**变量移位**（`<<`/`>>` 后跟非常量）；
- 要求**范围守卫**（三元/比较）——但**先剥掉移位运算符**，否则 `>>` 的 `>`
  会被误当成守卫；
- **常量移位不算**（不可能 UB）。

结果：**`RESULT: PASS -- every variable shift is range-guarded`**。

## 四、两处门禁缺陷（自测驱动修正）

1. **`GUARD` 正则把 `>>` 的 `>` 当成守卫** → 无守卫的宏被误判为有守卫。
   修法：先 `re.sub(r'<<|>>', ' ', body)` 再查比较符。
2. **`SHIFT` 正则只匹配变量移位** → 常量移位从不进入 `var_shifts` 过滤，
   该过滤成为**死代码**，变异 C（常量移位也报告）**SURVIVED**。
   修法：正则同时匹配常量与变量移位，让过滤有真实工作。

## 五、自测与变异

自测（`.opencode/tmp/sp266_selftest.py`）五个用例：有守卫 PASS / 无守卫 FAIL
且点名 / **常量移位不报告** / 对象式宏不报告 / 三元守卫 PASS。

| 变异 | 结果 |
|---|---|
| A：禁用守卫检测 | **KILLED** |
| B：移除移位运算符剥离 | **KILLED**（`>>` 被当成守卫） |
| C：常量移位也报告 | **KILLED**（用例 3） |
| D：禁用函数式宏识别 | **KILLED** |
| 还原后 | selftest rc=0 |

## 六、C0

`cmake --build build-deliver` 零错误；ctest **124/124 通过**；
`perf-floor-gate.sh` SUMMARY: PASS（10/3/8）。
十二个门禁全部 rc=0。

## 未验证

- 只查**移位**未定义行为；其他 UB 来源（除零、溢出、越界）未纳入；
- 守卫判定是**启发式**（有三元/比较即认为有守卫）——不验证守卫是否
  真的覆盖移位量的全部越界值；
- `AEAD_VERSION_MAKE`/`AEAD_STATIC_ASSERT` 无变量移位，门禁对它们无话可说。
