import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-521 值标志的"晚失败"：configure 后才在 cmake 内部报错，错误不提真正的 flag
[症状] `--jobs notanumber` 先完整 configure（0.9s + 生成），再在 cmake 内部失败，
     错误信息是 cmake usage，**不提 `--jobs`**——用户看到"cmake 不认识 --parallel
     的参数"，而非"你传了非法的 --jobs"。
[根因] 值标志的值**从不校验**，原样透传给下游工具；下游的报错不含上游 flag 名。
[判据] ① 脚本接受值标志时，**必须在参数解析阶段校验值**（枚举/正整数/路径存在），
     错误信息**点名自己的 flag**；② 判据：对每个值标志，用非法值实跑一次，
     确认 rc≠0 且错误信息含该 flag 名；③ 晚失败的代价是**浪费时间 + 误导诊断**。
[实测] 加守卫后 `--jobs notanumber` rc=2 点名 `--jobs`；`--jobs 0` rc=2。
[同族] D-520（参数门禁探针陷阱）、D-517（探针缺陷）。

## D-522 自测夹具必须含"只有目标路径才能发现"的输入
[症状] 变异 B（内联 `--flag=value` 不检查）**SURVIVED**——
     夹具的内联值是 `--compiler=gcc`（**合法**），跳过内联检查不产生任何失败。
     改夹具为 `--compiler=bogus`（**非法**）后立即 **KILLED**。
[根因] 夹具只覆盖"合法输入"，而变异只影响"非法输入"的处理路径。
[判据] ① 每个变异都应有**对应的夹具输入**，且该输入只在变异生效时才暴露；
     ② 值校验类夹具必须同时含**合法值**（确保不误报）与**非法值**（确保不漏报）；
     ③ 判据：变异 + 夹具必须形成**唯一**失效路径（同 SP251 变异 A 的教训）。
[实测] 非法内联夹具 + 变异 B → selftest rc=1（`both illegal values must be reported`）。
[同族] D-519（变异冗余）、D-520（探针陷阱）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **A value flag must validate its value at argument-parse time and name its own "
    "flag in the error.** `--jobs notanumber` was passed straight to `cmake --parallel`, so "
    "the script configured the whole tree (0.9 s + generation) and only then failed inside "
    "cmake with a usage message that never mentioned `--jobs`. For every value flag, run it "
    "once with an illegal value and confirm rc != 0 and the flag's name in the error — a late "
    "failure costs time and misdirects diagnosis (SP252, D-521).\n"
    "- **A selftest fixture must include an input that only the target path can catch.** A "
    "mutant that stopped checking inline `--flag=value` survived because the fixture's inline "
    "value was legal (`--compiler=gcc`) — skipping the check produced no failure. Changing the "
    "fixture to an illegal inline value (`--compiler=bogus`) killed the mutant immediately. "
    "Pair every mutant with an input that exposes it only when the mutant is active, and cover "
    "both a legal value (no false positive) and an illegal one (no false negative) (SP252, "
    "D-522).\n"
)
marker = "- **When a mutant survives, first prove the mutation actually changes behavior.**"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

