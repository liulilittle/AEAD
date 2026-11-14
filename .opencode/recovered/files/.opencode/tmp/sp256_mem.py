import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP256：`bench_common` 选项解析——**先排除误报**：`bench_x86 --reps 50` 无效，'
    '实为 `int main(void)` **根本不读 argv**（不是解析缺陷）。'
    '真正用 `bench_parse_opts` 的 `aead_perf_bench` 实测：'
    '`--reps 65536x` → **TIMEOUT 挂死**（尾随垃圾解析为 65536 轮）、'
    '`--reps notanumber`/`0` 静默用 3、`--warmup notanumber` 静默用 0、'
    '`--lengths 64x,128` 静默截断。'
    '**修法**：新增 `bench_parse_nonnegative(s,out,allow_zero)`（拒空串/前导 `-`/尾随垃圾），'
    '`--reps` 用 `allow_zero=0`、`--warmup` 用 `allow_zero=1`（0=无预热，测试在用）、'
    '`--lengths` 允许 0（默认列表第一项）。'
    '**两次过度严格纠正**：初版 `--warmup` 要求正整数 → **破坏 `bench_smoke` 测试**（ctest 变红）；'
    '初版 `--lengths` 拒 0 → 但 0 合法。判据：收紧校验前先查既有调用方。'
    '**变异 2/2 KILLED**：A（删尾随垃圾检查）→ **被 TIMEOUT 判定失败**；'
    'B（`--warmup` 跳过校验）→ 行为断言。build/SP256-BENCH-COMMON-OPTS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP256 — `bench_common` 选项解析：`--reps 65536x` 挂死
**先排除误报**：`bench_x86 --reps 50` 报告 "median of 9 rounds"——
`tests/x86/bench_x86.c:279` 是 `int main(void)`，**根本不读 argv**；
不是解析缺陷。真正用 `bench_parse_opts` 的是 `aead_perf_bench`。
**实测 `aead_perf_bench`**：`--reps 65536x` → **TIMEOUT**（解析为 65536 轮）；
`--reps notanumber`/`0` → rc=0 静默用 3；`--warmup notanumber` → rc=0 静默用 0；
`--lengths 64x,128` → rc=0 静默按 `[64]`（`end == p` break）。
**修法**：`bench/bench_common.c` 新增 `bench_parse_nonnegative(s,out,allow_zero)`
（拒空串/前导 `-`/尾随垃圾；`allow_zero=0` 时拒 0）；
`--reps` 用 `allow_zero=0`；`--warmup` 用 `allow_zero=1`（0=无预热）；
`--lengths` 允许 0（默认列表第一项）。
**两次过度严格纠正**：① 初版 `--warmup` 要求正整数 → **破坏 `bench_smoke`**
（它用 `--warmup 0`），ctest 变红 → 改 `allow_zero=1`；
② 初版 `--lengths` 拒 0 → 但 0 合法 → 改为允许。
**判据**：收紧参数校验前，必须先查**既有调用方**（测试/脚本）用了哪些值。
**实测修复后**：9 个非法输入全部 rc=2 点名 flag；8 个合法输入（含
`--warmup 0`/`--lengths 0`）全部 rc=0；ctest bench 4/4 通过。
**变异 2/2 KILLED**：A（删 `*end != '\\0'`）→ **被 TIMEOUT 判失败**
（自测显式把 `TimeoutExpired` 判失败，否则挂死会漏掉）；
B（`--warmup` 跳过校验）→ 行为断言。
**C0**：`aead_perf_bench` 严格警告集零错误零警告（一次 `-Werror=shadow` 已修）。
报告 `build/SP256-BENCH-COMMON-OPTS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

