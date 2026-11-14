import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP272：公共头文件自包含性门禁——33 个头，**三项全部通过**'
    '（C99 独立编译 / C++11 独立编译 / 双重包含安全）。'
    '新增门禁 `scripts/check-header-self-containment.sh`（每头写独立 TU，'
    '`-Werror` 编译——只靠 guard 不够，头必须拉入全部定义）：**PASS**。'
    '**两处门禁缺陷**（自测驱动）：① `cd "$(dirname "$0")/.."` 强制回到真树 '
    '→ 夹具从未被测，加 `ROOT` 参数覆盖；② `-Iinclude` 相对 CWD 解析 → '
    '改 `-I"$ROOT/include"`。**一处自测缺陷（关键）**：初版自测只打印输出、'
    '不检查退出码 → 变异 A/B 全部 SURVIVED；改 `expect()` 断言 PASS/FAIL + '
    '具体检查名后 **2/2 KILLED**。**另一处**：`cpponly.h` 初版用 `void *` '
    '返回（C++ 合法）→ 改隐式 `void*`→`int*` 转换才触发。'
    'build/SP272-HEADER-SELF-CONTAINMENT.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP272 — 公共头文件自包含性门禁
**清点**：33 个公共头，**三项全部通过**（C99 独立编译 / C++11 独立编译 /
双重包含安全）。
**新门禁** `scripts/check-header-self-containment.sh`：每头写独立 TU，
`-Werror` 编译——只靠 guard 不够，头文件必须拉入它用到的全部定义
→ `PASS -- every public header is self-contained`。
**两处门禁缺陷**（自测驱动）：① `cd "$(dirname "$0")/.."` 强制回到真树
（夹具从未被测，门禁始终审计真树）→ 加 `ROOT` 参数覆盖；
② `-Iinclude` 相对 CWD 解析（夹具目录下 `good.h` 也编译失败）
→ 改 `-I"$ROOT/include"`。
**自测四夹具**：`good.h` PASS / `noguard.h`（仅双重包含 FAIL）/
`cpponly.h`（仅 C++ FAIL）/ `uses_other.h`（仅 C99 FAIL）。
**一处自测缺陷（关键）**：初版自测只**打印**门禁输出、不检查退出码
→ 变异 A/B **全部 SURVIVED**（夹具正确触发 FAIL，但自测仍 rc=0）；
改 `expect()` 断言 PASS/FAIL + **具体检查名**后 **2/2 KILLED**。
**另一处**：`cpponly.h` 初版用 `void *` 返回（C++ 合法）→ 不触发；
改为**隐式 `void*` → `int*` 转换**（C 合法、C++ 非法）后才触发 C++ 检查。
**C0**：无 C 代码改动，编译门不适用；十六个门禁全部 rc=0。
报告 `build/SP272-HEADER-SELF-CONTAINMENT.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

