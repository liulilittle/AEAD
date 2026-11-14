import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-501 "auto" 不是后端名：按算法分发的层级让 `auto` 标签失去信息量
[症状] perf-floor-gate 的 digest 行只标 `auto(norm)`，而 x86 侧行一直命名
     （gfni/avx512/public-api）。digest 分发器按算法选不同 tier
     （SHA-512→avx2、SHA3/SHAKE→bmi、BLAKE2b→soft），且有三个 auto=0 tier，
     故 `auto` 未说明测的是哪条路径，违反 §1.9。
[根因] "auto" 在 x86 侧是单一后端（本机 best=gfni，等价于命名），在 digest 侧
     却是**按算法变化**的选择；把它当作后端名只在单一选择时成立。
[判据] ① 标签必须能唯一确定被测路径：当"auto"随算法/CPU 变化时，它不是名字；
     ② 报告生成器应从**可观测来源**读取实际选择（此处=test_digest_dispatch
     的 `dispatch: <算法> -> <tier>` 日志），而不是沿用调用方的措辞；
     ③ 读不到时回退到 `auto` 并**如实标注**，禁止编造 tier 名。
[实测] 修复后 sha-512→avx2(norm)、sha3-256/512→bmi(norm)、blake2b→soft(norm)；
     日志缺失时回退 auto(norm)（诚实）。
[同族] D-497（基准不命名后端）、D-499（规则要可证伪）。

## D-502 ctest -V 输出带行号前缀，按字段位取值的解析会全落空
[症状] `digest_tier_from_dispatch_log()` 用 `$1 == "dispatch:" && $2 == key`
     解析日志，实测**零匹配**；同一行用 `index()` 定位子串则正常。
[根因] `ctest -V` 把测试自身的输出逐行加上**源文件行号前缀**：
     实际行是 `75: dispatch: SHA-512     -> avx2`，`$1` 是 `75:` 而非 `dispatch:`。
[判据] ① 解析任何 ctest `-V`/测试框架输出前，先看**真实字节**（`cat -A`/`od -c`），
     不要假设字段位置；② 用子串定位（`index()`）而非字段位取值，对前缀更鲁棒；
     ③ 日志解析类自测的夹具必须**复刻真实输出格式**（含前缀），否则测的是
     一个生产上不存在的形状。
[实测] 夹具 `75: dispatch: SHA-512     -> avx2` → avx2；SHA3-256→bmi；BLAKE2b→soft。
[同族] D-484（锚点失效）、D-494（local rc=$? 恒 0）——同属"解析口径错误"。

## D-503 printf 多参数只写第一行，自测夹具因此缺行
[症状] 自测夹具写 `printf 'a\\n' 'b\\n' 'c\\n' > file`，文件**只有 a 一行**，
     三条断言里两条对着不存在的行跑，自测一开始是红的。
[根因] `printf` 的格式串只含一个 `\n`（无 `%s`），多余的参数不会产生输出行；
     需要每行一个格式串，或用 `%s\n` 反复消费。
[判据] ① 写多行夹具时每行一个 `printf`，或 `printf '%s\n' "a" "b" "c"`；
     ② 自测夹具的行数要与断言数对应，且**先验证夹具本身**（`wc -l`）；
     ③ 自测变红时先怀疑夹具，再怀疑被测函数。
[实测] 改每行一个 printf 后 5 项 tier 断言全 PASS。
[同族] D-317（旧二进制静默运行）、D-498（陈旧产物掩盖失败）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **\"auto\" is not a backend name when the dispatcher's choice varies per algorithm — and the "
    "label must come from an observable source, not from the caller's wording.** perf-floor-gate "
    "labelled digest rows `auto(norm)` while x86 rows named `gfni`/`avx512`; on the digest side "
    "`auto` resolves to `avx2` for SHA-512, `bmi` for SHA3/SHAKE and `soft` for BLAKE2b, with three "
    "`auto=0` tiers in the table, so the label did not say which path ran (violating the doc's own "
    "§1.9). Read the selection from the dispatch test's log (`dispatch: <alg> -> <tier>`), and when "
    "the log is absent fall back to `auto` **and say so** rather than inventing a tier (SP243, D-501).\n"
    "- **Never assume field positions in `ctest -V` output — every test line carries a source-line "
    "number prefix.** Parsing `dispatch: SHA-512 -> avx2` with `$1 == \"dispatch:\" && $2 == key` "
    "matched nothing, because the real line is `75: dispatch: SHA-512     -> avx2` and `$1` is `75:`. "
    "Locate the substring (`index()`) instead of trusting field offsets, and make the selftest fixture "
    "reproduce the real format including the prefix — otherwise the test exercises a shape production "
    "never emits (SP243, D-502).\n"
    "- **`printf 'a\\n' 'b\\n' 'c\\n' > f` writes only the first line — a format string with one "
    "conversion consumes one argument.** A selftest fixture built that way contained one line while "
    "three assertions ran, so two of them tested nothing and the selftest failed for the wrong reason. "
    "One `printf` per line (or `printf '%s\\n' \"a\" \"b\" \"c\"`), and verify the fixture's own line "
    "count before trusting a red selftest — suspect the fixture first (SP243, D-503).\n"
)
marker = "- **Every ctest invocation overwrites"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

