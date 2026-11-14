import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-531 上限取值必须实测——"能跑完"不等于"不会让人等一小时"
[症状] 给 `--lengths` 设上限时，64 MiB 与 16 MiB 两次都设得太松
     （`--lengths <上限> --reps 3` 均 TIMEOUT>90 s）；4 MiB 实测 56 s 才合适。
     `--warmup` 设 60000 ms 时，16 个默认长度 × 60 s = 16 分钟。
[根因] 上限凭直觉设定，未实测"最坏合法组合"的耗时。
[判据] ① 上限必须让**最坏合法组合**在可接受时间内完成——
     不是"能跑完"，而是"不会让人等一小时"；② 判据：对每个上限，
     实测 `上限值 × 最坏 reps` 与 `上限值 × 最坏 lengths` 的耗时，
     超预算就收紧；③ `--warmup` 这类**每行**参数要乘行数（16 个默认长度）。
[实测] 64 MiB→TIMEOUT、16 MiB→TIMEOUT、4 MiB→56 s（采用）；
     `--reps 10000` 1.1 s（采用）；`--warmup 5000`（采用）。
[同族] D-529（收紧校验前先查调用方）、D-530（挂死判失败）。

## D-532 合法数字也能挂死——解析修复挡不住"无上限的合法值"
[症状] `--reps 100000000` 与 `--lengths 1073741824` 都是**合法正整数**，
     SP256 的"拒尾随垃圾/拒负号/拒 0"全部放行 → 仍然挂死。
[根因] 解析修复只挡"格式错误"，不挡"格式合法但数量级荒谬"。
[判据] ① 对"工作量"类参数（轮数/迭代数/长度/超时），
     除格式校验外必须加**上限**；② 判据：上限值必须实测
     （D-531），且错误信息**带范围**（`in [1, 10000]`）；
     ③ 与 SP254/SP255/SP256 的关系：那三轮修"格式"，本轮修"量级"——
     两者互补，缺一不可。
[实测] 加 `bench_parse_bounded` 后超限 5 例全部 rc=2 带范围。
[同族] D-528（strtoul 无校验）、D-530（挂死判失败）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **An upper bound must be measured, not guessed — \"it finishes\" is not "
    "\"it won't make someone wait an hour\".** 64 MiB and 16 MiB for `--lengths` "
    "both timed out (>90 s) with three reps; 4 MiB took 56 s and was adopted. "
    "`--warmup` is per-row, so 16 default lengths × 60 s = 16 minutes — 5000 ms "
    "was chosen instead. For every bound, measure the worst legal combination "
    "(max length × worst reps) and tighten until it fits the budget (SP257, D-531).\n"
    "- **A legal number can still hang — format validation does not bound "
    "magnitude.** `--reps 100000000` and `--lengths 1073741824` are perfectly "
    "valid positive integers, so rejecting trailing garbage, a leading minus and "
    "zero (SP254–SP256) let them straight through to a multi-hour hang. Any "
    "\"amount of work\" option (rounds, iterations, length, timeout) needs a "
    "ceiling as well as a format check, and the error should state the range "
    "(`in [1, 10000]`) (SP257, D-532).\n"
)
marker = "- **Before tightening an argument check, enumerate what existing callers"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

