import io

# ---------- plan.md ----------
p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP243：perf-floor-gate 报告补后端标签（§1.9 合规）——初判"已按 soft+各加速后端分别记录"，'
    '逐表核对发现 digest 行只标 `auto(norm)`，而 digest 分发器按算法选不同 tier'
    '（SHA-512→avx2、SHA3/SHAKE→bmi、BLAKE2b→soft）且有三个 auto=0 tier，'
    '故 `auto` 未说明测的是哪条路径（§1.9 禁止的形态）。新增 `digest_tier_from_dispatch_log()` '
    '从门禁本就运行的 `test_digest_dispatch` 日志读取 tier，行标签改为 `<tier>(norm)`；'
    '日志缺失时回退 `auto(norm)`（诚实说明未验证）。两个实现陷阱已纠正：'
    '① ctest `-V` 输出带行号前缀（`75: dispatch: …`），按 `$1..$4` 取字段全落空；'
    '② printf 多参数只写第一行，致自测夹具缺行、三条断言两条跑空。'
    '**自测补强**：原有三个自测（classification/summary/coverage）全用合成输入、'
    '从不调用该函数，第一轮变异（丢弃 tier 输出）因此**存活**；新增 `run_tier_lookup_selftest()` '
    '后用真实函数驱动带行号前缀的夹具，变异转为 **KILLED**。'
    '`perf-floor-gate --selftest` ALL PASS（56/56 + 5 项 tier 断言），完整门禁 SUMMARY: PASS。'
    'build/SP243-FLOOR-GATE-BACKEND-LABELS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

# ---------- process.md ----------
p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP243 — perf-floor-gate 报告补后端标签
**发现**：digest 行只标 `auto(norm)`，而 digest 分发器按算法选不同 tier
（SHA-512→avx2、SHA3/SHAKE→bmi、BLAKE2b→soft），且有三个 auto=0 tier
（avx512/blake2-avx2/ppc-sha）⇒ `auto` 未说明测的是哪条路径，违反 §1.9。
x86 侧一直命名（gfni/avx512/public-api），只有 digest 侧缺失。
**修复**：新增 `digest_tier_from_dispatch_log()`，从门禁本就运行的
`test_digest_dispatch` 日志（`AEAD_TEST_VERBOSE=1`）读 tier，行标签改为
`<tier>(norm)`；日志缺失回退 `auto(norm)`（诚实说明未验证具体路径）。
修复后：sha-512 avx2(norm)、sha3-256/sha3-512 bmi(norm)、blake2b soft(norm)。
**两个实现陷阱**：① ctest `-V` 输出带行号前缀（`75: dispatch: …`），
按 `$1..$4` 取字段全落空 ⇒ 改 `index()` 定位子串后切分；
② printf 多参数只写第一行 ⇒ 自测夹具缺行、三条断言两条跑空（自测一开始是红的），
改每行一个 printf。
**自测补强**：原有三个自测全用合成输入、从不调用该函数，
第一轮变异（丢弃 tier 输出）**存活**；新增 `run_tier_lookup_selftest()`
（带行号前缀夹具 + 非门禁算法返回空 + 日志缺失返回空）后变异 **KILLED**。
`perf-floor-gate --selftest` ALL PASS（56/56 + 5 项 tier 断言）；
完整门禁重跑 SUMMARY: PASS（10/3/8 全过）。
**文档同步**：`docs/perf-floor-gate.md` 新增后端标签说明表与 auto=0 tier 的理由。
报告 `build/SP243-FLOOR-GATE-BACKEND-LABELS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

