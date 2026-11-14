# SP246 — 覆盖门禁的 glob 盲区：六棵"隐形"树与文档化排除的推广

## 背景

SP245 收尾时把"其余在共享树跑 ctest 的脚本是否也需排除清单机制"列为候选。
本轮先做全仓扫描，发现了一个**更根本的问题**：覆盖门禁根本看不见六棵树。

## 一、全仓扫描：哪些脚本在共享树跑 ctest

| 脚本 | 调用形式 | 风险 |
|---|---|---|
| `perf-floor-gate.sh` | `-N` + 多次 `-R` | 已修（SP244 包装） |
| `qemu-cross-suite.sh` | 单次完整 `-E` | 已修（SP245 排除清单） |
| `build-wsl.sh` | 单次完整 | 无风险（覆盖后仍完整） |
| `build-all.sh` | 单次完整（clang aarch64） | 无风险 |
| `sp5-tls-gate.sh` | `-R tls` | **本轮修**（排除清单） |
| `tls-legacy-gate.sh` | `-R 'tls\|kdf\|sp5\|cxx\|api_core'` | **本轮修**（排除清单） |
| `test-async-usability.sh` | `-R` + `-E` 两次 | **本轮修**（排除清单） |
| `test-tls-asio.sh` | `-R 'tls_asio\|net_echo'` | **本轮修**（排除清单） |
| `install-consume.sh` | 单次完整（在 scratch 消费者树） | 无风险 |
| `des_gate.sh` / `build-s390x-endian.sh` / `aead-mutation.sh` / `qemu-matrix.sh` | 无 ctest 调用 | —— |

## 二、真正的发现：六棵树对门禁不可见

`check-tree-coverage.sh` 的 glob 是 `"${ROOT}"/build-* "${ROOT}"/build/wsl-*`，
只覆盖 **`build-<name>`** 与 **`build/wsl-<name>`** 两种形式。
而六棵树位于 **`build/<name>`**（无 `wsl-` 前缀）：

```
build/async-usability   build/sp5-tls   build/sp5b-asio
build/sp5b-asio-off     build/tls-legacy-fix   build/tsan
```

它们全部**已配置、已构建、已执行**，却从未被门禁检查过。
把 glob 扩为 `"${ROOT}"/build-*/ "${ROOT}"/build/wsl-*/` 后，
门禁立即报出 **6 个 GAP**——这正是它该报的（这些树的记录确实为空壳）。

**取证自伤**：清点注册数时我再次用了 `ctest -N`（D-508 第三次自伤），
把这三棵交叉树的日志清空；已逐棵重跑各自门禁/完整套件恢复。

## 三、修法：扩大 glob + 推广排除清单

1. **glob 扩为 `build-*` 与 `build/*/`**（后者覆盖 `build/<name>`）。
   同时修掉一个潜在缺陷：原 glob 无尾斜杠，会匹配**文件**；加 `/` 后只匹配目录。
2. **四个跑子集的门禁**（`sp5-tls-gate.sh`、`tls-legacy-gate.sh`、
   `test-async-usability.sh`、`test-tls-asio.sh`）各写
   `Testing/Temporary/excluded-tests.txt`，复用 SP245 的按名字比对。
   名字从 `CTestTestfile.cmake` 读，**不用 `ctest -N`**（会覆盖日志）。

结果：

```
check-tree-coverage: 36 test-bearing tree(s) checked, 0 gap(s), 0 partial
RESULT: PASS -- every configured tree has been executed in full
```

其中六棵显示为
`OK ... (documented exclusions: ...)`，`sp5b-asio` 排除 119 项、
`sp5-tls`/`tls-legacy-fix` 各排除 106/103 项。

## 四、自测补强（否则变异会存活）

排除逻辑原先**零覆盖**：两个变异（"排除匹配恒真"、"PARTIAL 不计数"）
在所有旧自测下**全绿存活**。新增三条断言：

- 文档化排除 → `OK ... documented exclusions: t2`；
- 未文档化的 shortfall → `PARTIAL`；
- 清单写了一条**实际已跑**的测试（`t1`），而真正缺的 `t3` 未文档化 → `PARTIAL`。

**夹具缺陷修正**：原夹具写 `add_test(NAME t1 ...)`，ctest 把字面量 `NAME`
当作测试名，`ctest -N` 报 `NAME` 而非 `t1`，按名字比对永远看不到夹具里的名字。
改为 `add_test(t1 ...)`。

## 五、变异测试

| 变异 | 结果 |
|---|---|
| 排除匹配恒真（任何名字都算已文档化） | **KILLED**：selftest rc=1，5 条断言失败 |
| PARTIAL 不计数（SP240 前的行为） | **KILLED**：selftest rc=1 |
| glob 缩回旧形式 | **预期内存活**——这正是该 bug 本身（树不可见，不报错） |
| 还原后 sha256 | 与变异前逐字节一致 |

## 未验证

- `build/<name>` 形式的其他树（如 `build/bench`、`build/pq`）是否也应纳入；
  本轮只加了 glob，未逐树核对它们是否"已配置且已执行"。
- 四个门禁的排除清单在**多次运行**后是否稳定（每次重算，理论上幂等），
  未做重复运行一致性实测。
- `sp5b-asio-off` 与 `tsan` 无专属门禁，其记录由一次性 `ctest -j4` 产生，
  不含排除清单；它们当前恰好是完整记录，但**下一次若有排除需求**将再次不匹配。
