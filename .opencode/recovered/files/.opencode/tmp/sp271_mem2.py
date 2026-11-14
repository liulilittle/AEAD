import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-563 `#` 指令必须分类——条件编译延续家族，定义/包含打断家族
[症状] 两个门禁对 `#` 行处理相反：`check-internal-comments.py` 跳过**所有**
     `#` 行（延续家族），`check-doc-api-comments.py` **从不**跳过（保守）；
     同一规则在 SP269 曾造成 **151 误报**（`#define` 是 section 分隔符）。
[根因] 同为 `#` 行，语义不同：`#if`/`#endif` 是**函数体的一部分**，
     `#define` 是 **section 边界**。
[判据] ① 跳过 `#` 行前先判类型：`#if`/`#ifdef`/`#ifndef`/`#else`/`#elif`/
     `#endif` **延续**家族；`#define`/`#include`/`#pragma` **打断**家族；
     ② 判据：若同一条规则在两个门禁里造成相反后果，必须细化规则；
     ③ 判据：`#define` 之后 / `#if` 之后的函数分别测试，确认分类生效。
[实测] 两处统一为 `re.match(r'#\\s*(if|ifdef|ifndef|else|elif|endif)\\b', s)`；
     自测用例 7（`#define` 打断）触发；变异 D（全跳过）KILLED。
[同族] D-562（同型不同义）、D-558（回溯放宽误报）。

## D-564 规则歧义在未造成实际错误时也要修——"当前无错误"不是不修的理由
[症状] 清点发现当前代码库中紧邻函数的 `#` 指令只有 3 处（`if`/`else`/`define`），
     规则歧义**尚未**造成实际错误。
[根因] "尚未出错"被当成"无需修"。
[判据] ① 规则歧义是**隐患**：一旦有人在 `src/` 加 `#define` 紧邻函数，
     门禁会把远处的注释当成覆盖（SP269 已演示 151 误报的后果）；
     ② 判据：同类规则在**任一处**造成过误报，必须在**所有**使用处统一。
[实测] 本轮统一两个门禁；变异 D 证明旧规则会被用例 7 抓住。
[同族] D-562（同型不同义）、D-541（夹具滞后）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **Classify `#` directives before deciding whether one continues a "
    "comment-covered family: conditional compilation continues it, "
    "`#define`/`#include`/`#pragma` break it.** `#if`/`#endif` wrap arch-"
    "specific bodies of the same function; `#define` is a section boundary, "
    "and skipping it lets a distant comment look like it covers the function "
    "(the SP269 151-false-positive trap). Two gates had opposite rules; both "
    "now match `#\\s*(if|ifdef|ifndef|else|elif|endif)\\b` (SP271, D-563).\n"
    "- **Fix a rule ambiguity even when it has not yet caused an error — "
    "\"no error today\" is not a reason to leave it.** Only three directives "
    "sit next to functions today, but the rule would misfire the moment "
    "someone adds a `#define` beside a function. When the same rule caused a "
    "false-positive storm in one gate, unify every gate that shares it "
    "(SP271, D-564).\n"
)
marker = "- **An internal function's header comment is its ONLY documentation"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

