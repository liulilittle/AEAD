import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-523 静默兜底 + 虚假标签：值非法却打印用户传入的值，实际跑默认值
[症状] `--reps notanumber` 打印 `median of notanumber`，实际跑 **31** 次
     （benchmark 的 `strtol` 返回 0 → `reps_i > 0 ? reps_i : 31` 静默兜底）。
     `0`/`-1` 同样静默用 31。比"晚失败"更糟：**连报错都没有**。
[根因] 值标志的值从不校验，下游用"非法即默认"的兜底策略，
     而上游脚本**打印用户传入的值**作为标签——标签与实际不符。
[判据] ① 脚本打印的**任何数值标签**必须与实际使用的值一致；
     若下游可能兜底，上游**必须先校验**，否则标签是假的；
     ② 判据：对每个值标志，传入非法值，确认 **rc≠0 且错误信息点名 flag**，
     且输出里**不含**任何"已运行"的痕迹（如 `median of`）；
     ③ "静默兜底"本身不是错误——错误的是**不告诉用户**。
[实测] 加守卫后 `notanumber`/`0`/`-1`/`3.5` 全部 rc=2 点名 `--reps`；
     `--reps=3` 真的跑 3 次（"median of 3"、"3 paired ratios"）。
[同族] D-521（`--jobs` 晚失败）、D-522（夹具必须含目标路径输入）。

## D-524 自测用副本测守卫，变异删真实脚本不影响副本——变异不可见
[症状] 初版自测用**夹具副本**的脚本测 `--reps` 守卫；
     变异（删除**真实脚本**的守卫）**不影响副本**，自测仍通过，
     变异**不可见**——自测空转。
[根因] 自测验证的是**副本**的行为，而变异施加在**真实文件**上，两者不同源。
[判据] ① 自测必须**复制真实文件的文本**、在副本上施加变异，
     断言"真实文件拒绝 **且** 变异副本不拒绝"；
     ② 判据：变异必须改变**被测对象**的行为，否则变异无效
     （同 SP251 变异 A 冗余、SP252 变异 B 夹具不含目标输入）；
     ③ 变异脚本必须**自检变异是否真的生效**（此处断言变异副本不拒绝）。
[实测] 改为复制真实脚本文本后，变异 **KILLED**（selftest rc=1）。
[同族] D-519（变异冗余）、D-522（夹具输入）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **A silent fallback plus a printed label is worse than a late failure.** "
    "`--reps notanumber` printed `median of notanumber` while the benchmark actually ran "
    "31 repetitions — its `strtol` returned 0 and `reps_i > 0 ? reps_i : 31` silently "
    "substituted the default, and the script never validated the value. `--jobs` at least "
    "errored (late); `--reps` did not error at all. Any numeric label a script prints must "
    "match what actually ran: validate the value before the downstream tool can fall back, "
    "and confirm with an illegal value that rc != 0, the error names the flag, and the "
    "output contains no trace of the run (SP253, D-523).\n"
    "- **A selftest that exercises a copy cannot see a mutation applied to the real file.** "
    "The `--reps` guard selftest ran a fixture copy of the script, so removing the guard "
    "from the real script left the copy unchanged and the mutant was invisible — the "
    "selftest passed while verifying nothing. Copy the real file's text, apply the mutation "
    "to the copy, and assert both that the real file rejects and the mutated copy does not; "
    "also self-check that the mutation actually took effect (SP253, D-524).\n"
)
marker = "- **A value flag must validate its value at argument-parse time and name its own"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

