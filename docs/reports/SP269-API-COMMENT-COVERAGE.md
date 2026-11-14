# SP269 — API 声明的注释覆盖：3 个未文档化的公共函数

## 背景

SP268 查了枚举成员注释位置——本轮扩展到 **API 声明的注释覆盖**。

## 一、清点

- `AEAD_API` 声明：**160** 个。
- **无头文件注释**（报告）：**29** 个——多数是**家族式**声明（一个注释覆盖
  连续一组）或紧随 struct/typedef 上下文的声明。
- **头文件与 docs 都无**（真正未文档化）：**3** 个。

## 二、真实发现：3 个未文档化的公共函数

| 函数 | 头文件 | docs |
|---|---|---|
| `aead_hmac_clear` | 无注释 | 无 |
| `aead_tls13_schedule_master` | 无注释 | 无 |
| `aead_tls13_schedule_clear` | 无注释 | 无 |

**根因**：docs 只文档化了 **SHA-256 专用变体**（`aead_hmac_sha256_*`、
`aead_tls13_finished_*` 等），而**通用族**（`aead_hmac_*`、
`aead_tls13_schedule_*`）作为公共 API 却完全未文档化。

## 三、修复

1. **头文件**：为 3 个函数加注释（`include/aead/aead_kdf.h`）；
2. **docs**：`docs/api/aead_kdf.en.md` / `.zh.md` 各加两节——
   **"Generic HMAC (any digest)"** 与 **"TLS 1.3 key schedule (RFC 8446 §7.1)"**，
   覆盖整个通用族（10 个函数）。

## 四、新门禁

`scripts/check-doc-api-comments.py` 两项检查：
1. **游离注释**（FAIL）：注释块与后续声明之间有**空行** → 注释看似文档声明
   但附着断裂；
2. **未文档化**（FAIL）：声明**既无头文件注释**（含家族式覆盖）**又不在
   `docs/api` 中** → 真正未文档化。

**家族式覆盖**：连续一组声明共享上方一个注释是合法的（如 `aead_sha*`
一次性函数族）——门禁回溯连续声明到注释。

结果：**`RESULT: PASS -- every API declaration is documented`**。

## 五、一处被证伪的启发式

初版"未覆盖"判定回溯时**跳过 `#define`/typedef/struct**，期望找到家族注释
→ **151 个误报**（把 section 分隔符 `#define` 当成了可跳过的行）。
**证伪**：回退到**只回溯连续声明**的简单规则（32 个候选），再用
`docs/api` 覆盖过滤（29 个在 docs 中）→ **3 个真实缺口**。
**教训**：回溯规则每放宽一步，误报数量级上升——**先用 docs 覆盖过滤，
再考虑放宽**。

## 六、自测与变异

自测（`.opencode/tmp/sp269_selftest.py`）六个用例：有注释 PASS /
**游离注释 FAIL（仅 detached 计数）** / 家族式覆盖 PASS /
**未文档化 FAIL 且点名** / docs 已文档化 PASS /
**`#define` 隔开注释与声明 → 未覆盖**。

| 变异 | 结果 |
|---|---|
| A：禁用游离检测 | **KILLED**（用例 2） |
| B：忽略 docs 覆盖 | **KILLED**（用例 5） |
| C：覆盖回溯跳过 `#define` | **KILLED**（用例 6） |
| 还原后 | selftest rc=0 |

**一处自测修正**：初版用例 2 的声明同时未文档化，**变异 A 与"未文档化"
检查共同杀死**（无法区分）；改为在 docs 中声明该函数后，变异 A 只能被
**detached 计数**杀死。

## 七、C0

`cmake --build build-deliver` 零错误零警告；ctest **124/124 通过**
（`perf_floor_headroom` 再次红是头文件改动后重建导致 hash 变化，重跑
`perf-floor-gate.sh` 后 PASS，非回归）。
十五个门禁全部 rc=0。

## 未验证

- "家族式覆盖"只回溯**连续声明**——若注释与声明之间隔了 `#define`，
  即使语义相关也判为未覆盖（用例 6 即此例，判为 FAIL 是保守的）；
- `docs/api` 覆盖检查是**文本搜索**（函数名出现即算覆盖），不验证 docs
  是否真的描述了签名/语义；
- 只查 `AEAD_API` 声明；`static inline` 内部函数未纳入。
