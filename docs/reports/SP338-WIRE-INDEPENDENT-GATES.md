# SP338 — 将 3 个变异敏感门禁接入 `check-doc-gates.sh`

## 背景

SP333 验证 3 个独立门禁（`check-text-encoding.py`、`check-floor-model.py`、
`digest-ship-check.sh`）变异敏感性（3/3 KILLED），但**未接入门禁集**——
本轮接入。

## 一、接入内容

`scripts/check-doc-gates.sh:30-34` 的 `GATES` 数组新增 3 项：

```bash
check-header-self-containment.sh
check-text-encoding.py      # 新增
check-floor-model.py        # 新增
digest-ship-check.sh        # 新增
../tests/oracle/check_kat_coverage.sh
```

门禁总数 **17 → 21**。

## 二、验证

- **门禁集**：21/21 PASS（`RESULT: PASS -- all 21 documentation/code gates passed`）；
- **变异测试**：3/3 KILLED
  - `check-text-encoding.py`：注入 U+FFFD → rc=1；
  - `digest-ship-check.sh`：改函数名 → `RESULT: FAIL`；
  - `check-floor-model.py`：改 model floor → `RESULT: FAIL -- 1 floor(s) disagree`；
- **恢复后**：21/21 PASS；
- **C0**：构建零错误零警告；ctest rc=0（124 测试，1 跳过）。

## 三、未验证

- 未验证 TLS interop 门禁（`tls1011-interop.sh`/`tls12-psk-interop.sh`）的
  接入（依赖外部 OpenSSL，运行慢）；
- 未验证 `check-missing.sh`/`isa-kernel-census.py`（非门禁，不接入）。
