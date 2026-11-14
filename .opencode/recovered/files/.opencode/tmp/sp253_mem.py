import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP253：`--reps` 静默兜底——**比 `--jobs` 更糟**：值从不校验，'
    'benchmark 用 `strtol` + `reps_i > 0 ? reps_i : 31` **静默兜底**，'
    '脚本打印 `median of notanumber` 实际跑 31 次（**假标签**）。'
    '`notanumber`/`0`/`-1` 全部静默用 31，连报错都没有。'
    '**修法**：`scripts/check-cxx-overhead.sh:32-40` 加快速失败守卫'
    '（非数字/0 → rc=2 点名 `--reps`，且**在 benchmark 运行前**生效）。'
    '实测 `--reps=3` 真的跑 3 次（值确实流到 benchmark）。'
    '**自测教训**：初版用夹具副本测守卫，变异删除真实脚本守卫**不影响副本**'
    '→ 变异不可见；改为**复制真实脚本文本**在副本上施加变异。'
    '**变异 KILLED**：删守卫后 `--reps notanumber` 不再被拒绝，先构建 benchmark。'
    'build/SP253-REPS-SILENT-FALLBACK.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP253 — `--reps` 静默兜底：值非法却打印虚假标签
**发现**：`--reps` 的值从不校验；`bench_cxx_overhead.cpp:126-128` 用
`strtol` + `reps_i > 0 ? reps_i : 31` **静默兜底**——`notanumber`/`0`/`-1`
全部静默用 31，而脚本打印 `median of notanumber`（**假标签**）。
比 SP252 的 `--jobs` 更糟：`--jobs` 至少报错（虽然晚），`--reps` 连报错都没有。
**修法**：`scripts/check-cxx-overhead.sh:32-40` 快速失败守卫
（非数字/0 → rc=2 点名 `--reps`）；实测 `--reps=3` 真的跑 3 次
（"median of 3"、"3 paired ratios"），值确实流到 benchmark。
**空值**：`--reps ''` 被 `${1:-9}` 替换为默认 9（正确行为，自测断言）。
**自测教训**：初版用**夹具副本**测守卫，变异删真实脚本守卫**不影响副本**
→ 变异不可见、自测空转。改为**复制真实脚本文本**在副本上施加变异，
断言"真实脚本拒绝 **且** 变异副本不拒绝"。
**变异 KILLED**：删守卫后 `--reps notanumber` 不再被拒绝，先构建 benchmark
（selftest rc=1）。**守卫位置正确性**：断言拒绝时输出不含 `median of`
（证明在 benchmark 运行前生效）。
报告 `build/SP253-REPS-SILENT-FALLBACK.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

