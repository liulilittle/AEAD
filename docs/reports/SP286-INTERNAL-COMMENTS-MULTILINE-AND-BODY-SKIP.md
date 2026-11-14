# SP286 — `check-internal-comments.py` 的多行 inline 函数漏检与家族体跳过

## 背景

SP285 收尾候选：`check-internal-comments.py` 的 `#` 指令分类（SP271 已统一，
是否有新指令形式）。

## 一、排查结论

`#` 指令分类无新形式（`if`/`else`/`endif` 已覆盖）。但发现**同型漏检**：
`INLINE` 正则要求 `{` 在签名**同一行**，且门禁用 `INLINE.match(line)`
（**逐行**）——真树 **56 个内部 inline 函数**（39 个 `{` 在下一行 +
17 个签名跨行）**从未被检查**（`total: 20` 而非 `76`）。

## 二、修法（两处）

1. **`INLINE` 正则**：`[^;{]*?`（非贪婪）+ `re.M`，允许签名跨行；
2. **门禁结构**：`INLINE.match(line)`（逐行）→ `INLINE.finditer(text)`
   （整文件）+ `start_line` 映射（行号 → 函数名）。

**修复后暴露 21 个真实未覆盖函数**（`total: 76`，`no covering comment: 21`）。

## 三、家族体跳过（第二处缺陷）

补注释后仍剩 7 个：`zip32`/`stz`/`sbox1-4`/`seed_s1_of_pre`。
**根因**：回退只跳过 **inline 起始行**，不跳过 **inline 函数体**——
家族注释后的第一个函数体阻止了后续成员被覆盖（SP271 规则的**真实缺陷**）。
**修法**：回退新增两条跳过规则——
- **inline 函数体**（`body_extent()` 用花括号匹配）；
- **空行**（家族成员间的空行不是 section 边界）。

真树 `no covering comment: 0`、PASS。

## 四、补注释（21 个，全部真实缺口）

| 文件 | 函数 |
|---|---|
| `aead_modes_internal.h` | `aead_store_be_partial` |
| `aead_arm_byteslice.h` | `aead_arm_zip16`/`zip32`/`zip64` |
| `aead_arm_ghash_internal.h` | `aead_arm_shr128_n` |
| `aead_atomic.h` | `aead_atomic_load_u32`/`store_u32` |
| `aead_internal.h` | `aead_hdr_init` |
| `aead_ghash_vp_internal.h` | `aead_gv_shl128`/`shr128`/`powers_init`/`powers32_init`/`powers8_init` |
| `aria_gfni_body.inc` | `ldz`/`stz`/`sbox1-4` |
| `seed_gfni_body.inc` | `seed_s0_of_pre`/`seed_s1_of_pre` |

## 五、自测与变异

自测（`.opencode/tmp/sp286_selftest.sh`）五项：真树 PASS /
`{` 下一行带注释 PASS / `{` 下一行无注释 FAIL / 家族体+空行跳过 PASS /
`#define` 打断家族 FAIL。

| 变异 | 结果 |
|---|---|
| A：逐行 `.match()`（旧盲区） | **KILLED** |
| B：无函数体跳过 | **KILLED** |
| C：无空行跳过 | **KILLED** |
| 还原后 | selftest rc=0 |

## 六、C0

- 改动 8 个源文件（仅注释）；`cmake --build build-deliver -j4` **rc=0**。
- ctest **124/124 通过**（`perf_floor_headroom` 首次红是陈旧测量记录，
  重跑 `perf-floor-gate.sh` 后 PASS，**非回归**）。
- 17 个文档/代码门禁全部 PASS。

## 七、未验证

- 未验证 `body_extent()` 对**嵌套花括号**（如 `if { }` 内嵌套）的处理
  （真树无此形态，但夹具未覆盖）；
- 未验证 `INLINE` 正则是否会误匹配**宏定义**（`#define` 行首）——
  `#define` 以 `#` 开头，不匹配 `^[ \t]*(?:static\s+inline|AEAD_INLINE)`。
