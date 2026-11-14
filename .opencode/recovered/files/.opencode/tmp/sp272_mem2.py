import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-565 门禁脚本的"自定位根目录"会让自测夹具形同虚设——必须允许 ROOT 覆盖
[症状] `check-header-self-containment.sh` 用 `cd "$(dirname "$0")/.."` 定位
     根目录，于是自测在夹具目录里运行门禁时，门禁**始终审计真树**（33 个），
     夹具根本没被测（`good.h`/`noguard.h`/`cpponly.h` 从未参与）。
[根因] 脚本把"我在哪"当成"被测对象在哪"。
[判据] ① 门禁必须允许**被测根目录覆盖**（`ROOT="${1:-$(pwd)}"`）；
     ② 所有路径（`-I`、glob、输出目录）都必须用**覆盖后的 ROOT**；
     ③ 判据：自测夹具的 `headers:` 计数必须**小于真树**（否则没测夹具）。
[实测] 加 `ROOT` 覆盖后夹具 `headers: 1`，真树 `headers: 33`。
[同族] D-540（空集通过）、D-561（扫描范围错报 0）。

## D-566 自测只打印不判退出码，变异会全部存活——自测必须断言判定
[症状] SP272 自测初版只**打印**门禁输出（`run_gate "$FIX" | grep ...`），
     不检查退出码 → 变异 A（禁 C++ 检查）/B（禁双重包含检查）
     **全部 SURVIVED**（夹具正确触发 FAIL，但自测仍 rc=0）。
[根因] 自测把"看到 FAIL 字样"当成"断言通过"。
[判据] ① 自测必须断言**退出码/判定行**（`RESULT: PASS` 存在与否）；
     ② 还要断言**具体检查名**（`FAIL (C++11): cpponly.h`）——
     否则"因别的原因 FAIL"也算通过；
     ③ 判据：变异后先看哪个判定行变化。
[实测] 改 `expect()` 断言 PASS/FAIL + 具体检查名后 **2/2 KILLED**。
[同族] D-559（用例单触发）、D-542（崩溃冒充击杀）。

## D-567 自测夹具必须触发"只有目标检查能发现"的输入
[症状] `cpponly.h` 初版用 `void *` 返回（C++ **合法**）→ C++ 检查不触发；
     变异 A（禁 C++ 检查）因此存活。
[根因] 夹具没有构造"只有 C++ 检查能发现"的输入。
[判据] ① 每个自测夹具必须触发**一个且仅一个**检查；
     ② 用 C 合法但 C++ 非法的构造（隐式 `void*` → `int*` 转换）；
     ③ 判据：夹具的 FAIL 行必须**只**来自目标检查。
[实测] 改隐式转换后 `FAIL (C++11): cpponly.h` 单独触发；变异 A KILLED。
[同族] D-522（夹具含只有目标路径能发现的输入）、D-559（单触发）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A gate script that locates its own root makes the selftest fixture '
    'vestigial — allow a ROOT override and use it for every path.** The '
    'self-containment gate ran `cd "$(dirname "$0")/.."`, so it audited the '
    'real tree no matter where it was invoked from and the fixture headers '
    'were never exercised. `ROOT="${1:-$(pwd)}"` plus `-I"$ROOT/include"` '
    'fixes it; the tell that the fixture is really scanned is that its '
    '`headers:` count is smaller than the real tree\'s (SP272, D-565).\n'
    '- **A selftest that only prints the gate output, without asserting the '
    'verdict, lets every mutant survive.** SP272\'s selftest grepped the '
    'output but never checked the exit code, so disabling the C++ check or '
    'the double-include check both left the selftest green. Assert PASS/FAIL '
    'AND the specific check name (`FAIL (C++11): cpponly.h`) so a failure for '
    'the wrong reason does not count as a pass (SP272, D-566).\n'
    '- **A fixture must trigger exactly one check, with an input only that '
    'check can find.** `cpponly.h` first returned `void *` (legal C++), so '
    'the C++ check never fired. An implicit `void*` -> `int*` conversion is '
    'valid C and invalid C++, which only the C++ compile can catch '
    '(SP272, D-567).\n'
)
marker = "- **Classify `#` directives"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

