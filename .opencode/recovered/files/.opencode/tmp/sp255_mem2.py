import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-527 源码文本断言"抓住"变异≠行为回归——必须验证行为是否真的改变
[症状] 变异 A（删除 `end == argv[i]`）被自测的**源码断言**抓住，看似 KILLED；
     但实测二进制**仍然拒绝**全部非法输入——因为 `*end != '\\0'` 才是
     拦住 `65536x` 的那一项，`end == argv[i]` 是冗余的。
[根因] 一个守卫有**多个条件**，变异只删其中一个，其余条件兜底；
     源码断言按"文本是否存在"判断，无法区分"冗余条件"与"承载行为的条件"。
[判据] ① 变异被**文本断言**抓住时，必须**再跑二进制**验证行为是否回归；
     若行为未变，变异是冗余的，**必须改锚点到真正承载行为的那一项**；
     ② 判据：变异 + 断言必须形成**唯一**失效路径——
     同一次变异在"文本"与"行为"两层都要验证（SP251 变异 A 冗余、
     SP252 变异 B 夹具不含目标输入、SP254 变异 B 被编译断言抓住）；
     ③ 自测应把**行为断言**作为权威，文本断言只作 tripwire。
[实测] 改锚点为 `*end != '\\0'` 后，变异 A' 使 `65536x` 静默按 65536 运行
     → 行为断言 **KILLED**。
[同族] D-519（变异冗余）、D-522（夹具输入）、D-526（类型变更防护）。

## D-528 `strtoul` 无校验的 benchmark 参数：`-1` 挂死、`0` 静默零次、`65536x` 截断
[症状] `bench_ed25519 -1` → **TIMEOUT**（ULONG_MAX 次迭代）；
     `bench_ed25519 notanumber`/`0` → **iterations=0**（跑零次）；
     `bench_digest -1` → "out of memory"；
     两者 `65536x` → 静默按 65536 运行。
[根因] `strtoul(argv[i], NULL, 10)` 不检查 `end` 指针与前导 `-`；
     调用方（benchmark）把 0 当合法值、把 ULONG_MAX 当合法迭代数。
[判据] ① 扫描全 benchmark 的 `strtoul`/`strtol`/`atoi`，
     凡 `end` 指针为 `NULL` 的**逐一实测**非法输入（`-1`/`0`/非数字/带后缀）；
     ② 判据：每个数值参数必须有"无数字/尾随垃圾/零/前导负号"四类拒绝；
     ③ 与 SP254 的 `parse_positive` 同构，可作为共享模式沉淀。
[实测] 两文件改严格解析后 4 类非法输入全部 rc=2 点名参数；
     ctest digest+pubkey 38/38 通过；文档无参调用 rc=0。
[同族] D-525（strtoul 前导 `-` 崩溃）、D-521（晚失败）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **A source-text assertion catching a mutant is not proof the behaviour "
    "regressed.** Removing `end == argv[i]` from a guard was caught by a text "
    "check, yet the binary still rejected every illegal input — `*end != '\\0'` was "
    "the term actually blocking `65536x`. When a text assertion fires, re-run the "
    "binary to confirm the behaviour changed; if it did not, the mutation is "
    "redundant and must be re-aimed at the load-bearing term. Treat behavioural "
    "assertions as the authority and text assertions as a tripwire (SP255, D-527).\n"
    "- **Scan every benchmark for `strtoul(argv[i], NULL, 10)` and test each one with "
    "`-1`, `0`, non-numeric, and trailing garbage.** `bench_ed25519 -1` spun forever "
    "(ULONG_MAX iterations → TIMEOUT); `notanumber`/`0` ran **zero** iterations "
    "silently; `bench_digest -1` printed \"out of memory\"; both silently truncated "
    "`65536x` to 65536. A NULL end pointer plus an unchecked sign turns a typo into a "
    "hang or a silent no-op. Each numeric argument needs all four rejections "
    "(no-digits / trailing garbage / zero / leading minus) — the same shape as "
    "SP254's `parse_positive` (SP255, D-528).\n"
)
marker = "- **`strtoul` does not reject a leading `-` — it wraps to ULONG_MAX and crashes.**"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

