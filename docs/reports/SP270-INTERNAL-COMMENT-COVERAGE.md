# SP270 — 内部 `static inline` 函数的注释覆盖

## 背景

SP269 查了 `AEAD_API` 公共声明——本轮扩展到 **`src/` 内部 `static inline`
函数**（它们没有 docs 页面，头文件注释是**唯一**文档）。

## 一、清点

- `src/` 内部 `static inline` / `AEAD_INLINE` 函数：**20** 个。
- **无注释**：**14** 个。

**一个探针缺陷**：初版只扫 `include/aead/`（0 个）——内部函数在 **`src/`**
内部头文件里。修正扫描范围后 20 个全部识别。

## 二、真实缺口（14 个）

| 族 | 函数 | 说明 |
|---|---|---|
| 核心 | `aead_hdr_valid` | 每个公共入口的上下文校验，无注释 |
| 字节序 | `aead_load_be64`/`le32`/`le64`、`aead_store_be32`/`be64`/`le32`/`le64` | 全代码库字节序处理的基础，无注释 |
| GFNI | `vxor`（ARIA）、`sload`/`sstore`/`sxor`/`sand`（SEED） | 向量包装器，无注释 |

## 三、修复

- `src/core/aead_internal.h`：`aead_hdr_valid` 加**契约注释**（每个公共入口
  调用、拒绝陈旧/外来指针）；字节序族加**两组注释**（load 族、store 族）；
- `src/x86/aria_gfni_body.inc`：`vxor` 加注释；
- `src/x86/seed_gfni_body.inc`：4 个向量原语加**一组注释**。

**C0**：build-deliver 零错误零警告；ctest **124/124 通过**
（`perf_floor_headroom` 再次红是头文件改动后重建导致 hash 变化，重跑后 PASS）。

## 四、新门禁

`scripts/check-internal-comments.py`：
- 解析 `src/` 下 `.h`/`.hpp`/`.inc` 的 `static inline`/`AEAD_INLINE` 函数；
- **家族式覆盖**：连续一组内联定义共享一个注释合法；
- **`#if`/`#endif` 不打断家族**（架构特定体之间的预处理行应被跳过）；
- **typedef/#define 打断家族**（保守：判为未覆盖）。

结果：**`RESULT: PASS -- every internal inline function has a comment`**。

## 五、自测与变异

自测（`.opencode/tmp/sp270_selftest.py`）六个用例：有注释 PASS /
**无注释 FAIL 且点名** / 家族式覆盖 PASS / **`#if` 分割的家族 PASS** /
**typedef 打断家族 FAIL** / **`AEAD_INLINE` 拼写被识别**。

| 变异 | 结果 |
|---|---|
| A：禁用覆盖检测 | **KILLED**（用例 2） |
| B：预处理行打断家族 | **KILLED**（用例 4） |
| C：`AEAD_INLINE` 拼写被丢弃 | **KILLED**（用例 6） |
| 还原后 | selftest rc=0 |

**一处自测修正**：初版用例 5 用 `#define` 分割家族，但门禁**有意**跳过
`#` 行（与 SP269 的 C 变异同型）→ 用例 5 误判为 PASS；改用 **typedef** 分割
（非预处理行）后才真正触发"打断家族"。

## 六、C0

`cmake --build build-deliver` 零错误零警告；ctest **122/124** → 重跑
`perf-floor-gate.sh` 后 **124/124 通过**。
十六个门禁全部 rc=0。

## 未验证

- 只查 `src/` 内部头文件；`include/aead/` 的 `AEAD_INLINE` 宏定义本身
  无函数体，不适用；
- 家族式覆盖的"跳过 `#` 行"规则与 SP269 的"跳过 `#define` 导致 151 误报"
  **相反**——此处 `#if` 包裹的是**同族函数**，而 SP269 的 `#define` 是
  **section 分隔符**；两者语境不同，但规则未做区分（潜在风险）；
- 只查注释**存在性**，不查内容。
