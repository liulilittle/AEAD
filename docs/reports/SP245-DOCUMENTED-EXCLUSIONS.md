# SP245 — 交叉套件的"文档化排除"与 PARTIAL 判定对齐

## 背景

SP244 收尾时把"核查 `qemu-cross-suite.sh` 是否也在共享树留下 PARTIAL"列为候选。
本轮执行该核查，结论分两半：**脚本本身不产生 PARTIAL，但它暴露了 PARTIAL
判定的一个盲区**。

## 一、`qemu-cross-suite.sh` 不产生 PARTIAL（结构性）

脚本对每架构只跑**一次完整** `ctest`，参数只可能是
`-j` / `-E <exclude>` / `--timeout` / `--output-on-failure`——
`CTEST_ARGS` 的构造点仅 3 处（`scripts/qemu-cross-suite.sh:213-220`），
**没有任何 `-N` 或 `-R`**。一次完整运行留下的就是完整记录，
不存在"被更小的调用覆盖"的情形。

**取证过程中的自伤（第三次踩同一陷阱）**：我用 `ctest -N` 清点三棵交叉树的
注册数，**每次都覆盖了它们的 LastTest.log**（D-479）。已逐棵重跑交叉套件恢复
（riscv64 100/100、arm32 99/99、aarch64 102/102，均 PASS）。
**教训**：清点注册数应从 `CTestTestfile.cmake` 读，不要用 `ctest -N`。

## 二、真正的盲区：排除的测试让"完整记录"少一条

恢复后，三棵交叉树的记录分别是 100/101、99/100、102/103——**各少一条**。
少的那条都是 `pq_slhdsa`：`qemu-cross-suite.sh:49` 默认
`EXCLUDE='pq_slhdsa'`，理由（SP218）是 SLH-DSA 签名约 1e9 周期，
在 qemu-user 下跑不完。

于是 PARTIAL 规则如实报出 `recorded < registered`，但**这个"不完整"是设计
的一部分**：套件本来就不该跑那条。门禁无法区分"被排除"与"被漏跑"。

## 三、修法：排除清单 + 判定对齐

1. `qemu-cross-suite.sh` 在跑完后于
   `$BUILD/Testing/Temporary/excluded-tests.txt` 写下排除项与理由；
   无排除时删除该文件（不残留过期声明）。
2. `check-tree-coverage.sh` 改为**按名字比对**而非按计数：
   用注册名集合减去记录名集合得到 `shortfall`，
   **只有当 shortfall 里的每个名字都在排除清单中**才算完整；
   否则仍是 PARTIAL，并打印 `unexplained-missing=N`。

```
OK  build-deliver-aarch64  tests=103  recorded=102 (documented exclusions: pq_slhdsa)
OK  build-deliver-arm32    tests=100  recorded=99  (documented exclusions: pq_slhdsa)
OK  build-deliver-riscv64  tests=101  recorded=100 (documented exclusions: pq_slhdsa)
check-tree-coverage: 30 test-bearing tree(s) checked, 0 gap(s), 0 partial
RESULT: PASS -- every configured tree has been executed in full
```

按名字比对而非"计数相减"是关键：后者会让一份写错的排除清单凭空放宽判定。

## 四、变异测试

| 变异 | 结果 |
|---|---|
| 忽略排除清单（回到计数判定） | **KILLED**：rc=1，三棵交叉树全部 PARTIAL |
| 排除清单里写入一条**实际已跑**的测试（`pq_slhdsa,digest_kat`） | **KILLED**：rc=1——该名字不在 shortfall 里，不能成为借口 |
| 还原后 sha256 | 与变异前逐字节一致 |

## 五、顺带修正

`check-tree-coverage.sh` 原先对每棵树只取 `ctest -N` 的**计数**；
本轮在同一备份窗口内**同时取注册名列表**（`reg_names`），
避免第二次 `ctest -N` 再次覆盖日志（第一版实现就犯了这个错）。

## 未验证

- 其他套件（`build-wsl.sh` 等）若有类似排除，未逐一核查；
  目前只有 `qemu-cross-suite.sh` 写排除清单。
- 排除清单的格式（`excluded=` 单行、空格分隔）只有本门禁一个消费者，
  未做多消费者一致性核对。
