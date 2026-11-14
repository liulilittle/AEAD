# SP217 — 两个报告消费者在"行消失"时静默缩水（fail-open 同型两处）

**日期：** 2026-11-08
**主机：** AMD Ryzen 9 7945HX，loadavg 0.93–1.07
**范围：** `scripts/assert-floor-headroom.py`、`scripts/assert-relative-baseline.py`
及两个 selftest。产品 C 代码零改动。

## 缺陷（先取证，不靠推测）

两个消费者都从 `build/perf-floor-gate/REPORT.md` 的同一张表取值，都**没有核对
"报告宣称测了哪些原语"与"实际解析出哪些行"是否一致**。行一旦消失，它们就当作少测几个原语，
照旧 PASS。

### 1. `assert-floor-headroom.py`

行解析带状态白名单 `('PASS','KNOWN-GAP','FAIL','SKIP')`。把 sm4-ctr 行的状态改成任一未列入的词
（模拟将来新增状态 / 改名 / 列位移），该行静默消失：

```
$ python3 scripts/assert-floor-headroom.py .opencode/tmp/sp217-warn.md
...
RESULT: PASS -- every floor is either below the measurement or a
declared design point with its lost range stated
```

报告头写着 `- primitives: aes-128-ctr ghash poly1305 sm4-ctr sha-512 sha3-256 sha3-512 blake2b`
（8 个），裁决表只剩 7 行，仍然 PASS。这正是 SP213 在门禁脚本里修掉的 fail-open 形状，上移了一层。

**修法**：新增 `parse_primitives()`，把报告自述的原语清单与裁决表的行集合对齐。

```
RESULT: FAIL -- the results table does not cover the advertised primitives
  no row for sm4-ctr (a status word or column change can drop it silently)
The report promises 8 primitive(s) and the table yields 7.
```

缺清单行的旧报告 → `RESULT: SKIP`（rc 77，与 SP182/184/186 的"格式代差就跳过"一致），
有清单但不一致 → FAIL。

### 2. `assert-relative-baseline.py`（同型，更隐蔽）

它只比对"两边都有"的原语，而 baseline 是**接受过的覆盖契约**。SKIP 行的 cpb 是 `n/a`，
`float()` 失败即被丢弃：

```
$ python3 scripts/assert-relative-baseline.py \  # 报告里 sm4-ctr 的 cpb 改成 n/a
    .opencode/tmp/sp217-rel-report.md .opencode/tmp/sp217-baseline.txt
RESULT: PASS -- 7 primitive(s) within 8% of the accepted baseline
```

baseline 有 8 个原语，报告只解析出 7 个，`sm4-ctr` 从此不再受基线保护，而结果仍 PASS。
**修法**：`missing = baseline \ report` 非空即 FAIL；报告里多出的新原语仍然只提示（没有可比基线）。

```
RESULT: FAIL -- the report drops 1 accepted primitive(s)
  sm4-ctr is in the accepted baseline but has no usable number in the report
A row whose cpb is not numeric (for example a SKIP row) leaves
this comparison, so the baseline silently stops guarding it.
```

`no-common-primitive`（原本期望 SKIP）随之改为 FAIL：baseline 全是报告里没有的原语，说明原语
被改名或报告被错配，不是"没有可比项"。真正该 SKIP 的只剩空 baseline（新增 `empty-baseline-skip`）。

## 同型排查（C9）

全仓 `*.py` 里按表格解析的只有这两处（`grep 'startswith\(.\| `.\)|split\(.\|.\)'` → 2 命中，均在上述文件）。
`check-floor-model.py` 校验公式而非报告表，`calibrate-digest-ref.py` 读基准输出，均不涉及行覆盖。

## 变异测试

`assert-floor-headroom.py`（4 处判定，3 变异全红）：

| 变异 | 结果 |
| --- | --- |
| `missing = []` | `FAIL coverage-missing-fail`（1/15） |
| `extra = []` | `FAIL coverage-extra-fail`（1/15） |
| 去掉 `return 77`（缺清单时继续） | `FAIL no-primitives-skip`（rc=1 want=77） |

**第一版 `coverage-extra-fail` 用例是假测试**：它把 advertised 设成 `['sm4-ctr']` 而表里只有 ghash，
`missing` 已经非空，删掉 `extra` 判定后用例照样红 → 变异存活。改为 advertised 是表的**真子集**
（`['ghash']`，表里另有 sm4-ctr）后，只有 extra 规则能让它红。

`assert-relative-baseline.py`（2 变异全红）：

| 变异 | 结果 |
| --- | --- |
| `if missing:` → `if False:` | `FAIL baseline-primitive-dropped`、`FAIL skipped-row-dropped`（2/14） |
| `missing = []` | 同上 |

两次变异恢复后 sha256 逐字节一致（`65b5fac1…` / `6a88be8d…`），selftest 15/15、14/14 全绿。

## 回归

- `ctest -R 'floor|perf'` 两树各 6/6 PASS
- 两树全量 `ctest` **121/121**、**120/120**
- `ninja: no work to do`（无 C 代码改动，C0 保持）
- 真实报告 `assert-floor-headroom.py build/perf-floor-gate/REPORT.md` → rc=0 PASS（8 原语全覆盖）

## 残余（未验证）

- 清理清单行本身被删的报告：走 SKIP 而非 FAIL（刻意的格式代差口径）。若要求"必须能自证覆盖"，
  应把该行纳入报告指纹，代价是格式升级。
- 六个外部架构仍只有 configure 级断言（D-393 老限制，未变）。

## 复现

```
python3 .opencode/tmp/sp217_doctor.py
python3 scripts/assert-floor-headroom.py .opencode/tmp/sp217-warn.md     # rc=1
python3 .opencode/tmp/sp217_mut.py                                       # 3 红 → 绿
python3 .opencode/tmp/sp217_rel_doctor.py
python3 scripts/assert-relative-baseline.py .opencode/tmp/sp217-rel-report.md \
    .opencode/tmp/sp217-baseline.txt                                     # rc=1
python3 .opencode/tmp/sp217_rel_mut.py                                   # 2 红 → 绿
python3 scripts/assert-floor-headroom-selftest.py                        # 15/15
python3 scripts/assert-relative-baseline-selftest.py                     # 14/14
```
