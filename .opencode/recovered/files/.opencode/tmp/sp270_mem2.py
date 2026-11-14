import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-560 内部函数的头文件注释是"唯一文档"——公共 API 有 docs 兜底，内部没有
[症状] `src/` 内部 `static inline` 函数 20 个，**14 个无注释**：
     `aead_hdr_valid`（每个公共入口的上下文校验）、7 个字节序辅助、
     6 个 GFNI 向量包装器。
[根因] 内部函数没有 docs 页面，头文件注释是唯一文档；缺失即完全无文档。
[判据] ① 内部函数的注释覆盖必须**独立检查**（不能靠 docs 兜底）；
     ② 家族式覆盖（连续一组共享一个注释）合法；
     ③ 判据：门禁必须扫 `src/` 内部头文件，而不是只扫 `include/aead/`。
[实测] 修复后 20/20 覆盖；探针修正（扫描范围）后 14 个缺口全识别。
[同族] D-557（公共 API 注释覆盖）、D-552（注释位置）。

## D-561 扫描范围错了会报"0 个"——内部函数在 src/ 不在 include/
[症状] 初版探针只扫 `include/aead/` → **0 个内部函数**（假阴性），
     门禁报"0 checked"且 PASS（空集通过，D-540 同族）。
[根因] 内部 `static inline` 函数位于 `src/` 内部头文件，不在公共头。
[判据] ① 探针必须扫**对象实际所在的目录**；② 判据：先清点"对象在哪"
     （`grep -rn 'static inline' src/`），再定扫描范围。
[实测] 改扫 `src/` 后 20 个全识别。
[同族] D-540（空集通过）、D-545（块级跳过）、D-536（自我引用）。

## D-562 `#if` 分割的家族 vs `#define` 分隔的 section——同型不同义
[症状] 门禁"跳过 `#` 行以延续家族"在 SP269 造成 **151 误报**
     （`#define` 是 section 分隔符）；此处却**有意**跳过 `#if`/`#endif`
     （它们包裹同族函数的架构特定体）。
[根因] 同为 `#` 行，语义不同：`#if`/`#endif` 是**函数体的一部分**，
     `#define` 是**section 边界**。
[判据] ① 跳过 `#` 行前先判类型：`#if`/`#ifdef`/`#ifndef`/`#else`/`#endif`
     可跳过；`#define`/`#include`/`#pragma` 不可跳过；
     ② 判据：若同一条规则在两个门禁里造成相反后果，必须细化规则。
[实测] 自测用例 5 用 `#define` 分割时门禁不报（有意），改用 typedef 分割才触发。
[同族] D-558（回溯放宽误报）、D-559（用例必须单触发）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **An internal function's header comment is its ONLY documentation — "
    "public API has docs to fall back on, internals do not.** 20 "
    "`static inline`/`AEAD_INLINE` functions in `src/`, 14 with no comment: "
    "`aead_hdr_valid` (the context check every public entry makes), the byte-"
    "order load/store helpers, and the GFNI vector wrappers. Comment coverage "
    "for internals must be checked independently of docs (SP270, D-560).\n"
    "- **A probe pointed at the wrong directory reports \"0 found\" and the "
    "gate passes on an empty set.** Scanning only `include/aead/` found zero "
    "internal functions; they live in `src/` internal headers. Inventory "
    "where the objects actually are (`grep -rn 'static inline' src/`) before "
    "fixing the scan range (SP270, D-561; same family as D-540).\n"
    "- **`#if`/`#endif` and `#define` are both `#` lines but mean opposite "
    "things for a family run.** Skipping `#` lines to keep a family together "
    "is right when the preprocessor wraps arch-specific bodies of the same "
    "function (SP270), but wrong when `#define` is a section separator "
    "(SP269, 151 false positives). Classify the directive before skipping: "
    "`#if`/`#ifdef`/`#ifndef`/`#else`/`#endif` continue a run; "
    "`#define`/`#include`/`#pragma` end it (SP270, D-562).\n"
)
marker = "- **Every AEAD_API declaration needs a header comment"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

