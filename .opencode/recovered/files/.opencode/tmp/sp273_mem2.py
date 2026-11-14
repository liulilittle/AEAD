import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-568 门禁脚本的"自定位根目录"残留会让自测夹具形同虚设（SP272 回归）
[症状] `check-header-self-containment.sh` 在 SP272 加 `ROOT` 覆盖时**残留**
     `cd "$(dirname "$0")/.."`——自测在夹具目录运行门禁时，门禁**始终审计
     真树**（33 个），夹具从未被测。SP272 报告"PASS"基于真树（真树本就通过），
     夹具从未参与。
[根因] 修 `ROOT` 覆盖时只改了输出路径，没删掉"自定位"那一行。
[判据] ① 门禁脚本**禁止** `cd "$(dirname "$0")/.."` 与 `ROOT` 覆盖并存；
     ② 自测夹具的 `headers:` 计数必须**小于真树**（否则没测夹具）；
     ③ 判据：`grep -n 'cd "$(dirname' scripts/check-*.sh` 必须为空。
[实测] 删除 `cd` 行后夹具 `headers: 1`，真树 `headers: 33`。
[同族] D-565（同型，SP272 初版）、D-540（空集通过）、D-561（扫描范围错报 0）。

## D-569 聚合门禁的"失败传播"无自测覆盖，变异恒存活
[症状] `check-doc-gates.sh` 用 `fail=0` + 每门禁 `|| fail=1` + 末尾
     `if [ "$fail" -ne 0 ]; then exit 1; fi`。变异 C 替换整个失败分支为
     `exit 0` 后，聚合在**真树**上仍 rc=0（真树全部门禁通过），
     变异**存活**——因为没有任何测试注入过失败门禁。
[根因] 聚合脚本的失败传播路径**从未被执行过**。
[判据] ① 聚合脚本必须有自测：**注入失败门禁 → 断言 rc=1**；
     ② 还要断言**具体门禁名**出现在输出中（否则"因别的原因失败"也算通过）；
     ③ 判据：变异 C（恒 `exit 0`）必须被自测 KILL。
[实测] 补自测第 3 项（注入失败门禁 → rc=1）后变异 C **KILLED**。
[同族] D-566（自测只打印不判退出码）、D-559（用例单触发）。

## D-570 变异必须破坏"退出路径"，只抑制打印不算变异
[症状] 变异 C 初版用 `if false; then` 包裹失败分支——只**抑制打印**，
     `exit 1` 仍在块内执行 → 脚本行为**未变**，变异无效。
[根因] 变异改的是"输出"而不是"控制流"。
[判据] ① 变异必须替换**整个控制流块**（含 `exit`），而非只改打印；
     ② 判据：变异后脚本的**退出码**必须与原始不同。
[实测] 改为替换整个失败分支为 `exit 0` 后，变异 C 真正破坏退出路径，
     自测 KILLED。
[同族] D-542（崩溃冒充击杀）、D-559（用例单触发）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A gate script that keeps `cd "$(dirname "$0")/.."` alongside a ROOT '
    'override silently audits the real tree, so the selftest fixture proves '
    'nothing.** SP272 added the ROOT override but left the self-locating `cd` '
    'line, so the fixture headers were never scanned and the PASS was based on '
    'the real tree alone. Delete the `cd`; the tell is that the fixture\'s '
    '`headers:` count must be smaller than the real tree\'s (SP273, D-568).\n'
    '- **An aggregate gate script needs a selftest that injects a failing '
    'sub-gate and asserts the aggregate exits non-zero.** Without it, a mutant '
    'that replaces the failure branch with `exit 0` survives on a clean tree '
    'where every gate passes. The selftest must also assert the specific gate '
    'name appears in the output, so a failure for the wrong reason does not '
    'count (SP273, D-569).\n'
    '- **A mutant must break the control flow, not just the output.** Wrapping '
    'the failure branch in `if false; then` only suppresses the print; the '
    '`exit 1` inside still runs, so the mutant is a no-op. Replace the whole '
    'block (including `exit`) and confirm the exit code actually changes '
    '(SP273, D-570).\n'
)
marker = "- **A gate script that locates its own root"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

