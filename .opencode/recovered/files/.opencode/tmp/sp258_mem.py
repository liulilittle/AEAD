import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP258：`--reps`×`--lengths` 组合上限——**单项上限挡不住组合爆炸**：'
    '`--reps 10000 --lengths 4194304` 两项都在 SP257 上限内，实测 **TIMEOUT>120 s**；'
    '`--reps 10000 --lengths 1048576` **TIMEOUT>60 s**。'
    '**组合上限实测驱动**（一次太松纠正）：10000×1 MiB=10^10 太松（仍挂死），'
    '**1000×1 MiB=10^9** 采用（实测 ~65-110 s）。'
    '修法：选项解析**结束后**算 `reps × longest_length`，超限 rc=2 点名两个值。'
    '实测超限 4 例全部 rc=2；默认/`10000×64`/`3×4 MiB` 全部 rc=0；ctest bench 4/4。'
    '**变异 2/2 KILLED**（移除组合检查；上限提高 100×）——都被挂死检测抓住。'
    '**四层递进**：格式（SP254/255）→ 单项量级（SP257）→ 组合量级（SP258）。'
    'build/SP258-BENCH-WORK-LIMIT.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP258 — `--reps`×`--lengths` 组合上限
**问题**：SP257 的单项上限挡不住组合——`--reps 10000 --lengths 4194304`
两项都合法，实测 **TIMEOUT>120 s**；`--reps 10000 --lengths 1048576` **TIMEOUT>60 s**。
**组合上限实测驱动**（一次太松纠正）：
10000×1 MiB=10^10 太松（`--reps 10000 --lengths 1048576` 仍 TIMEOUT）；
**1000×1 MiB=10^9** 采用（实测 ~65-110 s）。
**修法**：`bench/bench_common.c` 加 `BENCH_MAX_WORK`，选项解析**结束后**
算 `reps × longest_length`，超限 rc=2 点名两个值
（`--reps 10000 x --lengths 4194304 exceeds the work limit`）。
**为什么放解析后**：`--reps`/`--lengths` 可能任意顺序出现，乘积须两者都定。
**实测修复后**：超限 4 例全部 rc=2；默认/`10000×64`/`3×4 MiB` 全部 rc=0；
ctest bench 4/4 通过。
**变异 2/2 KILLED**：A（移除组合检查）→ `--reps 10000 --lengths 4194304 must be
rejected, not hang`；B（上限提高 100×）→ 同上（提高后重新通过并挂死）。
**四层递进**：格式（SP254/255）→ 单项量级（SP257）→ 组合量级（SP258）。
报告 `build/SP258-BENCH-WORK-LIMIT.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

