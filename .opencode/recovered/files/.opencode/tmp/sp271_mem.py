import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP271：`#` 指令分类——落地 D-562：两个门禁对 `#` 行处理相反'
    '（`check-internal-comments.py` 跳过所有 `#`；`check-doc-api-comments.py` '
    '从不跳过），同规则曾致 SP269 **151 误报**。清点：紧邻内联函数的指令 '
    '`if`×1/`else`×1；紧邻 `AEAD_API` 声明的 `define`×1（当前无实际错误）。'
    '**统一规则**：条件编译（`#if`/`#ifdef`/`#ifndef`/`#else`/`#elif`/`#endif`）'
    '**延续**家族（包裹同族函数的架构特定体）；`#define`/`#include`/`#pragma`'
    '**打断**家族（section 边界，跳过会让远处注释看似覆盖本函数）。'
    '**自测新增用例 7**（`#define` 打断家族 → 未覆盖）。'
    '**变异 D KILLED**（所有 `#` 行都跳过的旧模糊规则）。'
    'build/SP271-DIRECTIVE-CLASSIFICATION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP271 — `#` 指令分类：统一两个门禁的家族覆盖规则
**背景（D-562）**：`check-internal-comments.py` 跳过所有 `#` 行（延续家族），
`check-doc-api-comments.py` 从不跳过（保守）——同一规则在 SP269 曾造成
**151 误报**（`#define` 是 section 分隔符，被当成可跳过的行）。
**清点**：`src/` 内紧邻内联函数的指令 `if`×1/`else`×1；`include/aead/`
中紧邻 `AEAD_API` 声明的 `define`×1（当前无实际错误，但规则不分类是隐患）。
**统一规则**：两处都改为 `re.match(r'#\\s*(if|ifdef|ifndef|else|elif|endif)\\b', s)`——
**条件编译指令延续家族**（包裹同族函数的架构特定体）；
**`#define`/`#include`/`#pragma` 打断家族**（section 边界）。
**自测新增用例 7**：`#define` 打断家族 → `#define` 之后函数**未覆盖**。
**变异 D KILLED**（所有 `#` 行都跳过的旧模糊规则）；还原后 selftest rc=0。
`check-doc-api-comments.py` 规则未变（本就从不跳过 `#`），仅补注释说明。
**C0**：无 C 代码改动，编译门不适用；两个门禁均 PASS；其余十四门禁 rc=0。
报告 `build/SP271-DIRECTIVE-CLASSIFICATION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

