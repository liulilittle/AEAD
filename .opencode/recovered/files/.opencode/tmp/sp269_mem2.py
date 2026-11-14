import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-557 公共 API 必须"头文件注释或 docs"至少居其一——通用族最易漏
[症状] docs 只文档化 **SHA-256 专用变体**（`aead_hmac_sha256_*`），
     而**通用族**（`aead_hmac_*`、`aead_tls13_schedule_*`）作为 `AEAD_API`
     公共 API 却**头文件无注释、docs 无条目**（3 个函数完全无覆盖）。
[根因] 文档按"具体算法"组织，通用入口被当成内部构建块。
[判据] ① 每个 `AEAD_API` 声明必须**头文件注释或 docs 至少居其一**；
     ② 家族式声明（连续一组共享一个注释/一组 docs 条目）算覆盖；
     ③ 判据：门禁必须同时查头文件与 docs，任一有即算覆盖。
[实测] 修复后 160/160 覆盖；docs 补两节（10 个函数）。
[同族] D-552（注释位置）、D-540（空集通过）。

## D-558 覆盖回溯每放宽一步误报数量级上升——先用 docs 覆盖过滤再放宽
[症状] 判定"声明未被注释覆盖"时，回溯跳过 `#define`/typedef/struct
     以找到家族注释 → **151 个误报**（把 section 分隔符 `#define`
     当成了可跳过的行，跳过了整个 section 的注释）。
[根因] 回溯规则把"结构行"与"分隔行"混为一谈。
[判据] ① 回溯只跳过**连续声明**——每多跳过一类行，误报数量级上升；
     ② 先用 **docs 覆盖**过滤（29 个在 docs 中），再考虑放宽回溯；
     ③ 判据：151 → 32（只回溯声明）→ 3（docs 过滤后）即证伪放宽。
[实测] 回退到只回溯连续声明 + docs 过滤 → 3 个真实缺口。
[同族] D-554（内容语义误报）、D-541（夹具滞后）。

## D-559 自测用例必须让"哪个检查杀死变异"可区分——否则变异归属不明
[症状] 自测用例 2（游离注释）的声明**同时未文档化** → 变异 A（禁游离检测）
     与"未文档化"检查**共同杀死**自测，无法区分是哪个检查起作用。
[根因] 一个用例触发多个检查。
[判据] ① 每个自测用例必须**只触发一个检查**；
     ② 用 docs 声明该函数后，用例 2 的失败**只**来自 detached 计数；
     ③ 判据：变异后先看哪个计数变化（detached 还是 undocumented）。
[实测] 修正后变异 A 只被 detached 计数 KILLED。
[同族] D-541（夹具滞后）、D-542（崩溃冒充击杀）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **Every AEAD_API declaration needs a header comment OR a docs entry — "
    "and the generic family is the one that gets missed.** The docs organised "
    "by concrete algorithm (`aead_hmac_sha256_*`), so the digest-parameterised "
    "family (`aead_hmac_*`, `aead_tls13_schedule_*`) was public API with "
    "neither a header comment nor a docs entry — three functions had no "
    "coverage at all. Fixed with three header comments and two new doc "
    "sections (ten functions) (SP269, D-557).\n"
    "- **Every step you widen a coverage back-scan raises false positives by "
    "an order of magnitude — filter by docs coverage first.** Skipping "
    "`#define`/typedef lines while looking for the family comment produced "
    "151 false \"uncovered\" declarations (section separators were treated "
    "as skippable). Scanning back only over consecutive declarations gives "
    "32 candidates; filtering those against `docs/api` leaves 3 real gaps "
    "(SP269, D-558).\n"
    "- **A selftest case must trigger exactly one check, or you cannot tell "
    "which check killed the mutant.** Case 2 (detached comment) also left the "
    "declaration undocumented, so the detached-detection mutant was killed "
    "jointly with the undocumented check. Declaring the function in the docs "
    "fixture made the detached count the only signal (SP269, D-559).\n"
)
marker = "- **An enum member's comment must be a trailing comment"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

