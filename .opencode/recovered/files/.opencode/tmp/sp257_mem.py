import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP257：给 `--reps`/`--warmup`/`--lengths` 加上限——实测无上限时 '
    '`--reps 100000000` 与 `--lengths 1073741824`（1 GB）**都挂死**。'
    '**上限取值实测驱动**（两次太松纠正）：64 MiB/16 MiB 均 TIMEOUT>90 s，'
    '**4 MiB** 实测 56 s 采用；`--reps` 上限 **10000**（实测 1.1 s）；'
    '`--warmup` 上限 **5000 ms**（每行毫秒，16 行 × 60 s 弃用 60000）。'
    '修法：`bench_parse_bounded(s,out,allow_zero,max)`，错误信息带范围。'
    '实测超限全部 rc=2 带范围；at-limit 全部 rc=0；ctest bench 4/4 通过。'
    '**变异 2/2 KILLED**（移除 `--reps`/`--lengths` 上限）——'
    '**都被"挂死检测"抓住**（SP256 D-530 判据）。'
    'build/SP257-BENCH-BOUNDS.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP257 — 给 bench 选项加上限：把"多小时挂死"变成立即报错
**实测**：`--reps 100000000` 与 `--lengths 1073741824`（1 GB）**都挂死**
（TIMEOUT>30 s）——与 `bench_ed25519 -1` 同类，但这次是**合法数字**，
SP256 的解析修复挡不住。
**上限取值实测驱动**（两次太松纠正）：
64 MiB/16 MiB 均 TIMEOUT>90 s → **4 MiB** 实测 56 s 采用（4× 默认最大 1 MiB）；
`--reps` 上限 **10000**（实测 `--reps 10000 --lengths 64` 1.1 s）；
`--warmup` 上限 **5000 ms**（每行毫秒，16 行 × 60 s 弃用 60000）。
**判据**：上限必须让**最坏合法组合**在可接受时间内完成——实测驱动，非直觉。
**修法**：`bench_parse_nonnegative` → `bench_parse_bounded(s,out,allow_zero,max)`；
`--reps` 用 10000、`--warmup` 用 5000、`--lengths` 用 4 MiB；
错误信息带范围（`needs an integer in [1, 10000]`）。
**实测修复后**：超限 5 例全部 rc=2 带范围；at-limit 3 例全部 rc=0；
ctest bench 4/4 通过。
**变异 2/2 KILLED**：A（移除 `--reps` 上限）→ `--reps 10001 must be rejected, not hang`；
B（移除 `--lengths` 上限）→ `--lengths 4194305 must be rejected, not hang`。
**两个变异都被"挂死检测"抓住**（SP256 D-530：显式把 `TimeoutExpired` 判失败）。
**C0**：`aead_perf_bench` 严格警告集零错误零警告。
报告 `build/SP257-BENCH-BOUNDS.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

