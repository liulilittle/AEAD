import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP247：覆盖门禁对账——按门禁 glob 枚举候选树 40 棵，配置树 40 棵，'
    '**36 含测试 + 4 无测试（NOTESTS）= 40，无遗漏**。'
    '新发现 18 棵嵌套 `empty/build` fixture（`verify-isa-flags.sh:505-534` 配置空 src/，'
    '明确不构建不执行，每棵注册 115–118 测试、无 LastTest.log）此前不可见；'
    'glob 只匹配一层。修法：glob 补 `"${ROOT}"/build/*/build/` 与 '
    '`"${ROOT}"/build-*/empty/build/`（后者修正尾斜杠匹配不到 `build-fixture/empty/build` 的缺口），'
    '排除按目录名 `*/empty/build/`（意图而非深度）。'
    '自测新增 Mutation 4（独立 fixture 断言不报 GAP/PARTIAL 且 PASS）；'
    '**变异存活后修正断言**（按 basename 报 `build` 而非 `fixture`）→ **KILLED**。'
    'build/SP247-COVERAGE-RECONCILIATION.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP247 — 覆盖门禁对账：40 棵配置树，36 棵被检查，18 棵嵌套 fixture
**对账**：按门禁 glob 枚举候选 62 棵，配置树 40 棵。36 含测试（门禁报告 36，
逐一匹配）+ 4 无测试（`build-bench` / `async-usability-off` / `install-consume` /
`wsl-release-native-shipped`，`LastTest.log` 为 121 字节空壳、无 CTestTestfile、
`CMakeLists.txt:785 if(AEAD_BUILD_TESTS)` 决定不注册）= 40，**无遗漏**。
**新发现**：18 棵嵌套 `empty/build` fixture（`verify-isa-flags.sh:505-534`
配置空 src/，明确不构建不执行，每棵 115–118 测试、无 LastTest.log）此前不可见
（glob `build/*/` 只匹配一层）。
**修法**：① glob 补 `build/*/build/` 与 `build-*/empty/build/`
（后者修正尾斜杠匹配不到 `build-fixture/empty/build` 的缺口）；
② 排除按目录名 `*/empty/build/`（fixture 意图，非布局巧合）。
**自测 Mutation 4**：独立 fixture（`build-fixture/empty/build`，1 测试、无日志），
断言不报 GAP/PARTIAL 且 `RESULT: PASS`。
**变异存活与修正**：初版按 `*fixture*` 匹配日志行，门禁按 `basename` 报 `build`
→ 变异**存活**（rc=0）；改断言 `RESULT: PASS` + 无 GAP/PARTIAL 行后 **KILLED**（rc=1）。
**夹具缺陷**：嵌套 fixture 初版放在主 fixture 内，被后续 `rm -rf "$FIX"` 删除。
报告 `build/SP247-COVERAGE-RECONCILIATION.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

