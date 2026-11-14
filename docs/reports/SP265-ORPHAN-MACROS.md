# SP265 — 孤儿宏报告：只存在于自身头文件的公共宏

## 背景

SP264 收尾候选：审计**只存在于自身头文件的公共宏**——既未在文档出现，
也未在 `src/`、`tests/`、`bench/` 中使用。这类宏要么是死重，要么是
未公开的 API 承诺。

## 一、清点

- 头文件公共宏（排除 include guard）：**355** 个。
- **只在自身头文件中出现的**：**12** 个（初版）。
  - 其中 **10 个**是 SP260 已判定为"有意的 API 面"并白名单化的
    （`AEAD_AES_BCAST_BYTES`、`AEAD_HKDF_MAX_OUT_BYTES` 等）；
  - **2 个新发现**：`AEAD_ROUND16`、`AEAD_ROUND64`。

## 二、真实发现：两个死抽象

`AEAD_ROUND16(n)` / `AEAD_ROUND64(n)` 是**函数式宏**（向上取整到 16/64），
位于 `aead_common.h` 的"Expanded key material sizes"小节——**位置不当**
（不是密钥尺寸），且**全仓库无任何使用**（`src/`、`tests/`、`bench/`、
`docs/` 全无）。

**验证**：仓库里所有取整都是**内联计算**（`& ~(size_t)15u`、
`(n + 15u) / 16u`），从不调用这两个宏——它们是**未被采用的重构残留**。

**处置**：**删除**（`include/aead/aead_common.h:123-124`）。

**C0**：`cmake --build build-deliver` 零错误；`ctest` **124/124 通过**
（`perf_floor_headroom` 首次红是**陈旧测量记录**——`bench_digest` 重建后
hash 变化，重跑 `perf-floor-gate.sh` 后 PASS，非回归）。

## 三、新门禁

`scripts/check-doc-orphans.py`：
- 扫描 `src/`、`tests/`、`docs/`、`bench/`（**不含 `scripts/`**——门禁脚本
  自身的清单不算使用）；
- 排除 include guard；
- 与 SP260 的 `KNOWN` 白名单对齐（已判定为有意 API 的宏不算"新孤儿"）；
- **新孤儿 → FAIL**（必须给理由或删除）。

结果：**`RESULT: PASS -- every orphan is justified in the SP260 whitelist`**。

## 四、一个门禁互扫陷阱（D-536 复发）

新门禁的 `KNOWN` 表列出了 SP260 白名单的 10 个宏名——而 SP260 的
`check-doc-macro-usage.py` 扫描 `scripts/`，于是**这 10 个宏突然"被使用"**，
SP260 门禁报 `FAIL whitelist: ... is now USED`（10 条）。

**修法**：`check-doc-macro-usage.py` 的 `all_text()` 同时排除
`check-doc-orphans.py`（**记录不是使用**，与 D-536 同族）。
**教训**：**两个门禁互相引用对方的清单时，必须双向排除**——单向排除
只解决一半。

## 五、自测与变异

自测（`.opencode/tmp/sp265_selftest.py`）六个用例：孤儿 + 已用 → FAIL 且点名；
仅已用 → PASS；文档提及 → PASS；测试使用 → PASS；KNOWN 白名单 → PASS 且标
`KNOWN`；include guard → PASS（不报告）。

| 变异 | 结果 |
|---|---|
| A：禁用 src 扫描 | **KILLED** |
| B：禁用 docs 扫描 | **KILLED** |
| C：禁用 tests 扫描 | **KILLED** |
| D：忽略 KNOWN 白名单 | **KILLED** |
| E：禁用 guard 排除 | **KILLED** |
| 还原后 | selftest rc=0 |

## 六、C0

`cmake --build build-deliver` 零错误；`ctest` **124/124 通过**；
`perf-floor-gate.sh` SUMMARY: PASS（10/3/8）。
十一个文档门禁全部 rc=0。

## 未验证

- 只查**函数式宏与对象式宏**的名字出现；宏的**值**一致性由 SP259 覆盖；
- `KNOWN` 白名单是**手工同步**的（与 SP260 的 WHITELIST 同源但独立维护）——
  两处清单若不同步，孤儿门禁会误报；
- 未检查宏名是否出现在 `.opencode/tmp/` 的夹具里（夹具不算使用，正确）。
