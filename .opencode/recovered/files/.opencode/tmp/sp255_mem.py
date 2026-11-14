import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP255：其他 benchmark 参数解析排查——扫全 20 个 benchmark，'
    '发现 `bench_digest`（`len`/`reps`）与 `bench_ed25519`（`iters`/`msg_len`）'
    '用 `strtoul(NULL)` 无校验。**实测比 SP254 更严重**：'
    '`bench_digest -1` → "out of memory"；`bench_ed25519 notanumber` → '
    '**iterations=0**（跑零次）；`bench_ed25519 -1` → **TIMEOUT（挂死）**；'
    '两者 `65536x` 都静默截断为 65536。'
    '**不是文档缺陷**（文档只写无参调用）。'
    '**修法**：两文件改严格解析（`end == argv[i]`/`*end != \'\\0\'`/`v == 0`/`argv[i][0] == \'-\'`），'
    '错误信息点名参数。**C0**：零错误零警告；ctest digest+pubkey **38/38 通过**。'
    '**变异 A 首轮"看似 KILLED"**：被源码断言抓住但**行为未变**——'
    '`*end != \'\\0\'` 才是拦 `65536x` 的那一项；改锚点后 **KILLED by 行为断言**。'
    'build/SP255-BENCH-ARGPARSE-SIBLINGS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP255 — 其他 benchmark 参数解析：`-1` 超时、`65536x` 静默截断
**扫描**：20 个 benchmark 源文件，`bench_digest`（211/214）与
`bench_ed25519`（32/33）用 `strtoul(NULL)` 无校验；
`bench_common.c:62` 是正确范例。
**实测**：`bench_digest -1` → "out of memory"；
`bench_ed25519 notanumber` → **iterations=0**；
`bench_ed25519 -1` → **TIMEOUT**（ULONG_MAX 次迭代）；
两者 `65536x` 静默截断为 65536。
**定性**：文档只写无参调用（实测 rc=0），非文档缺陷。
**修法**：两文件严格解析（`end == argv[i]`/`*end != '\\0'`/`v == 0`/
`argv[i][0] == '-'`），错误信息点名参数。
**C0**：零错误零警告；ctest digest+pubkey **38/38 通过**；
文档无参调用 rc=0。
**自测**：源码含守卫（tripwire）+ **二进制行为**（权威：4 非法输入全 rc=2
点名、不崩溃）+ 变异副本施加于真实文本。
**变异 A 首轮"看似 KILLED"**：被源码断言抓住，但**行为未变**——
`*end != '\\0'` 才是拦 `65536x` 的那一项；改锚点后 **KILLED by 行为断言**
（`65536x` 静默按 65536 运行）。
**教训（续 SP251/SP252）**：变异被源码文本断言抓住时，必须**再验证行为是否
真的回归**；若行为未变，变异是冗余的，必须改锚点到真正承载行为的那一项。
报告 `build/SP255-BENCH-ARGPARSE-SIBLINGS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

