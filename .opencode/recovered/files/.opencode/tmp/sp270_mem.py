import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP270：内部 `static inline` 函数注释覆盖——`src/` 内部头文件 20 个，'
    '**无注释 14 个**（`aead_hdr_valid`、7 个字节序辅助、6 个 GFNI 向量包装器）。'
    '**一个探针缺陷**：初版只扫 `include/aead/`（0 个）——内部函数在 `src/`。'
    '**修法**：`src/core/aead_internal.h` 加 3 组注释 + 两个 `.inc` 各加注释。'
    '**C0**：build-deliver 零错误、ctest **124/124**。'
    '新增门禁 `scripts/check-internal-comments.py`（家族式覆盖；'
    '`#if`/`#endif` 不打断家族；typedef/#define 打断家族）：**PASS**。'
    '**自测修正**：初版用 `#define` 分割家族，但门禁有意跳过 `#` 行'
    '（与 SP269 的 C 变异同型）→ 改用 typedef 分割才真正触发。'
    '**变异 3/3 KILLED**（A 禁覆盖检测、B 预处理打断家族、C 丢 AEAD_INLINE 拼写）。'
    'build/SP270-INTERNAL-COMMENT-COVERAGE.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP270 — 内部 static inline 函数的注释覆盖
**清点**：`src/` 内部 `static inline`/`AEAD_INLINE` 函数 **20** 个，
**无注释 14 个**（`aead_hdr_valid`、7 个字节序辅助、6 个 GFNI 向量包装器）。
**一个探针缺陷**：初版只扫 `include/aead/`（0 个）——内部函数在 **`src/`**
内部头文件里；修正扫描范围后 20 个全识别。
**修法**：`src/core/aead_internal.h` 加 3 组注释（`aead_hdr_valid` 契约、
字节序 load 族、字节序 store 族）+ `src/x86/aria_gfni_body.inc`（`vxor`）
+ `src/x86/seed_gfni_body.inc`（4 个向量原语）。
**C0**：build-deliver 零错误零警告；ctest **124/124 通过**
（`perf_floor_headroom` 再次红是头文件改动后重建导致 hash 变化，重跑后 PASS）。
**新门禁** `scripts/check-internal-comments.py`：解析 `src/` 下
`.h`/`.hpp`/`.inc` 的内联函数；**家族式覆盖**（连续一组共享一个注释）；
**`#if`/`#endif` 不打断家族**（架构特定体）；**typedef/#define 打断家族**
（保守：判未覆盖）→ `PASS -- every internal inline function has a comment`。
**自测六用例**：有注释 PASS / **无注释 FAIL 且点名** / 家族式覆盖 PASS /
**`#if` 分割的家族 PASS** / **typedef 打断家族 FAIL** /
**`AEAD_INLINE` 拼写被识别**。
**自测修正**：初版用例 5 用 `#define` 分割家族，但门禁**有意**跳过 `#` 行
（与 SP269 的 C 变异同型）→ 用例 5 误判 PASS；改用 **typedef** 分割
（非预处理行）后才真正触发"打断家族"。
**变异 3/3 KILLED**：A（禁覆盖检测）、B（预处理打断家族）、
C（丢 `AEAD_INLINE` 拼写）。
报告 `build/SP270-INTERNAL-COMMENT-COVERAGE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

