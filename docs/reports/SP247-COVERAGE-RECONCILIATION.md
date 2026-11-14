# SP247 — 覆盖门禁对账：40 棵配置树 vs 36 棵被检查，以及 18 棵嵌套 fixture 的处置

## 背景

SP246 遗留问题：`build/<name>` 形式的其他树是否已配置且已执行，避免下一批"隐形树"。
本轮做**完整对账**。

## 一、对账结果

按门禁自身的 glob 语义枚举候选树：

| 类别 | 数量 | 处置 |
|---|---|---|
| 顶层 `build-*` 与 `build/<name>` 配置树 | 40 | 门禁覆盖 |
| 其中含测试（`CTestTestfile.cmake`） | **36** | 门禁报告 36，**逐一匹配** |
| 其中无测试（消费者/基准树） | 4 | 门禁报 `NOTESTS`，正确 |
| 嵌套 `empty/build` fixture | **18** | **此前不可见**（本轮修复） |

**36 + 4 = 40**，与磁盘配置树总数一致，**无遗漏**。

四个 `NOTESTS` 树（`build-bench`、`build/async-usability-off`、`build/install-consume`、
`build/wsl-release-native-shipped`）的 `LastTest.log` 均为 121 字节空壳
（`Start testing / End testing`），无 `CTestTestfile.cmake`，
`CMakeLists.txt:785` 的 `if(AEAD_BUILD_TESTS)` 决定了它们不注册测试——
门禁的 `NOTESTS` 分类正确，**不是盲区**。

## 二、新发现：18 棵嵌套 `empty/build` 树不可见

`build/*/` 只匹配**一层**，而 `verify-isa-flags.sh:505-534` 会在
`<work>/empty/build` 下配置一个 **空 src/** 的 fixture（断言 placeholder 路径，
**明确不构建不执行**）。四个顶层 fixture 目录
（`build/verify-isa-flags*`、`build/sp213-*`、`build/sp214-*` 等）共含
**18 棵**嵌套 `empty/build` 树，每棵注册 115–118 个测试，**全部没有 LastTest.log**。

它们此前**从未被门禁检查**——若 glob 扩为递归，门禁会立刻报 18 个假 GAP。

## 三、修法：给 glob 加嵌套层 + 原则化排除

```sh
for d in "${ROOT}"/build-* "${ROOT}"/build/*/ "${ROOT}"/build/*/build/ \
         "${ROOT}"/build-*/empty/build/; do
    ...
    case "$d" in
        */verify-isa-flags|*/perf-floor-gate) continue ;;
        */empty/build/) continue ;;          # 配置期 fixture，非套件
    esac
```

排除**按目录名**（`empty/build`）而非按深度——`verify-isa-flags.sh` 的
fixture 语义就是"配置空 src/ 后不构建"，这是**意图**，不是布局巧合。

**glob 缺口修正**：`"${ROOT}"/build/*/build/` 带尾斜杠，只能匹配
`<root>/build/X/build`，匹配不到 `<root>/build-fixture/empty/build`；
补 `"${ROOT}"/build-*/empty/build/`。

## 四、自测补强（变异曾存活）

新增 Mutation 4：独立 fixture（`build-fixture/empty/build`，注册 1 个测试、
无 LastTest.log），断言门禁既不报 GAP/PARTIAL、且整体 `RESULT: PASS`。

**变异存活与修正**：第一版断言按 `*fixture*` 匹配日志行，而门禁按
`basename` 报 `build`，变异**存活**（selftest rc=0）。改为断言
`RESULT: PASS` 与"无 GAP/PARTIAL 行"后 **KILLED**（rc=1，2 条断言失败）。

**夹具缺陷**：嵌套 fixture 初版放在主 fixture 目录内，被后续
`rm -rf "$FIX"` 删除，导致断言永远看不到它；改为独立 fixture。

## 五、变异测试

| 变异 | 结果 |
|---|---|
| 删除 `*/empty/build/) continue` 排除 | **KILLED**：selftest rc=1，2 条断言失败 |
| 还原后 selftest | rc=0 |

## 未验证

- 18 棵嵌套 fixture 中，`build/async-usability/verify-isa-flags/empty/build`
  等**位于已检查树内部**的嵌套树，其存在是否会影响父树的记录（父树
  `async-usability` 当前 `recorded=119`，与排除清单一致，未受影响）。
- `build-*/empty/build/` 形式目前只有 fixture 命中；若将来有**真实**套件
  建在该路径下，会被静默排除——判据：`empty` 目录名是 fixture 的约定，
  真实套件不应使用。
