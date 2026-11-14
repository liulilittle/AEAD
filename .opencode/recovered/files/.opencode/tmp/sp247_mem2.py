import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-511 嵌套 fixture 目录让 glob 的"一层"假设失效；排除必须按意图（目录名）而非深度
[症状] 覆盖门禁 glob `build-*` + `build/*/` 只匹配一层；`verify-isa-flags.sh:505-534`
     在 `<work>/empty/build` 配置空 src/ fixture（明确不构建不执行），
     18 棵嵌套树每棵注册 115–118 测试、无 LastTest.log，**从未被检查**。
     若简单把 glob 改为递归，门禁会立刻报 18 个假 GAP。
[根因] ① glob 按**目录深度**决定可见性，而 fixture 的可见性应由**意图**决定；
     ② `"${ROOT}"/build/*/build/` 带尾斜杠，只能匹配 `<root>/build/X/build`，
     匹配不到 `<root>/build-fixture/empty/build`。
[判据] ① 排除嵌套树必须按**目录名**（`*/empty/build/`），并在注释里写明
     fixture 的语义来源（哪个脚本、哪一段、为什么不该跑）；
     ② glob 若要覆盖嵌套层，必须同时给 `build/*/build/` 与 `build-*/<x>/build/`
     两种形式，且**带尾斜杠**；③ 判据：门禁报告的"测试树总数"
     应与磁盘上"配置树总数"对账（SP247：36 + 4 NOTESTS = 40）。
[实测] 补 glob 后 18 棵嵌套 fixture 全部正确排除；门禁 rc=0、0 GAP/PARTIAL。
[同族] D-509（glob 盲区）、D-507（完整记录≠完整套件）。

## D-512 门禁自测按 basename 报告树名，断言用父目录名会永远匹配不到
[症状] 嵌套 fixture 的自测断言 `grep -qE '^(GAP|PARTIAL).*fixture'`，
     而门禁日志行用 `basename "$d"`（嵌套树报 `build`，父目录 `fixture` 不出现），
     导致"删除排除"的变异**存活**（selftest rc=0）。
[根因] 断言假设日志行含夹具的父目录名，实际只有 basename。
[判据] ① 自测断言日志行时，必须按门禁**实际输出的字段**匹配（basename），
     或改用与名字无关的判据（`RESULT: PASS` / 无 GAP/PARTIAL 行）；
     ② 新夹具必须**独立**于其他夹具（放在会被 `rm -rf` 删除的目录里会让断言
     永远看不到目标，且看不到任何失败）；③ 判据：变异必须真的改变 selftest 的
     rc，否则断言无效。
[实测] 改断言 `RESULT: PASS` + 无 GAP/PARTIAL 行后变异 **KILLED**（rc=1）。
[同族] D-510（printf 分隔符）、D-509（glob 盲区）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **A coverage gate's visibility must follow intent (directory name), not depth.** "
    "`verify-isa-flags.sh` configures `<work>/empty/build` fixtures with an empty src/ and "
    "deliberately never builds or runs them (115–118 registered tests, no LastTest.log). The gate's "
    "glob `build/*/` matched only one level, so 18 nested fixtures were invisible — and simply "
    "making the glob recursive would have produced 18 false GAPs. Exclude by directory name "
    "(`*/empty/build/`) with a comment citing the fixture's source, and pair the glob "
    "`build/*/build/` with `build-*/empty/build/` (trailing slash required — `build/*/build/` "
    "cannot match `build-fixture/empty/build`). Reconcile the gate's tree count against configured "
    "trees on disk: 36 test-bearing + 4 NOTESTS = 40, no omission (SP247, D-511).\n"
    "- **A selftest assertion must match the gate's actual output field.** A nested-fixture "
    "assertion grepped for `*fixture*`, but the gate logs `basename` (the nested tree reports "
    "`build`), so the mutant that dropped the exclusion **survived** (selftest rc=0). Assert "
    "`RESULT: PASS` and the absence of GAP/PARTIAL lines instead of a name that could belong to "
    "another tree; keep new fixtures independent of any directory a later block `rm -rf`s — "
    "otherwise the assertion can never see its target and can never fail (SP247, D-512).\n"
)
marker = "- **An exclusion list must be separated"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

