# SP227 — 独立门禁在八轮改动后仍然完好；清出 `/tmp` 违规

## 动机

SP219–SP226 对 `src/`、`tests/`、`CMakeLists.txt` 做了大量改动，而独立门禁
（不经过 ctest 的脚本）自那时起只被零散执行过。本轮做一次系统性校核：
脚本自身的记录 hash、以及依赖源码/产物的门禁输出。

## 一、门禁脚本的记录 hash 全部未变

| 脚本 | 记录值（SP213/214/216） | 实测 | 结论 |
|---|---|---|---|
| `verify-isa-flags.sh` | `7fa34c53…` | `7fa34c53…` | 一致 |
| `perf-floor-gate.sh` | `0b5db9d8…` | `0b5db9d8…` | 一致 |
| `assert-floor-headroom.py` | `65b5fac1…` | `65b5fac1…` | 一致 |
| `assert-relative-baseline.py` | `6a88be8d…` | `6a88be8d…` | 一致 |

## 二、依赖源码/产物的门禁重跑

| 门禁 | 结果 |
|---|---|
| `verify-isa-flags.sh` | **RESULT: PASS**（含 ppc64le 交叉 configure、空 src 回退路径） |
| `check-doc-snippets.sh --build-dir build-deliver --run` | **compiled=11 run=9 failed=0** |
| `perf-floor-gate.sh --selftest` | **56/56 coverage checks held** |
| `qemu-cross-suite.sh --selftest` | **7/7 verdict cases held** |
| `backend-gate-selftest.sh` | exit=0 |
| `qemu-refused-selftest.sh` | **RESULT: PASS** |
| `check-missing.sh` | **missing count: 0** |
| `digest-ship-check.sh` | **PASS（11 digest TUs，0 error / 0 warning，shipped flags）** |
| `qemu-sigill-selftest.sh` | exit=0（演示脚本；第 3 段的 FAIL 是 verifier 正确识别故意注入的 AES 探针） |

## 三、真实违规：九个门禁脚本把临时目录写在 WSL `/tmp`

AGENTS.md 硬约束："需要临时目录时用 `.opencode/tmp/`，**禁止使用系统 TEMP**"。
扫描 `scripts/*.sh` 发现 9 个脚本违规：

```
backend-gate-selftest.sh:15   W=/tmp/backend-gate
check-missing.sh:11,15,16,17  /tmp/defined.txt, /tmp/missing.txt
digest-ship-check.sh:6        OUT=/tmp/digest-ship-obj
install-consume.sh:34..104    /tmp/ic_cfg|build|inst|consumer|cbuild|run.log
install-consume-selftest.sh:22  /tmp/ic_neg.log
qemu-refused-selftest.sh:25   W=/tmp/refused-probe
qemu-sigill-selftest.sh:11,38,39,44,46  /tmp/sigill*
thread-safety.sh:27,32,41..77  /tmp/tsan_probe.$$, /tmp/tsan_*.log
tls1011-interop.sh:24         mktemp -d /tmp/t1011.XXXXXX
tls1011-extra-interop.sh:32   mktemp -d /tmp/t1011-extra.XXXXXX
```

**已修**：全部改为 `"$ROOT/.opencode/tmp/..."` 并加 `mkdir -p`；缺 `ROOT` 的四个
脚本补上定义。`bash -n` 10/10 通过；重跑受影响的门禁，结论与改动前一致
（backend-gate-selftest exit=0、qemu-refused PASS、check-missing 0、
digest-ship-check PASS、qemu-sigill exit=0）。

`qemu-cross-suite.sh` 中残留的两处 `/tmp/nowhere` 是 selftest 的**期望输出字符串**
（fixture），不是真实路径，未改。

## 四、变异测试（check-missing 真有检出能力）

```
基线：missing count: 0
变异：在 include/aead/aead_digest.h 追加
      AEAD_API int aead_sp227_probe_fn(void);
  → missing count: 1
  → aead_digest.h: aead_sp227_probe_fn
恢复（sha256 与基线一致）→ missing count: 0
MUTATION RESULT: PASS
```

## 五、副作用

- 变异触碰 `include/` ⇒ 内核指纹；因逐字节还原，`perf_floor_headroom` 仍 100%
  （`.opencode/tmp/sp226_sweep.sh` 的 11 树结论继续有效，本轮未重生成报告）。

## 未验证

- `install-consume.sh` / `install-consume-selftest.sh` / `thread-safety.sh` /
  两个 `tls1011-*-interop.sh` 本次只做了 `bash -n` 与静态改动核对，**未端到端重跑**
  （它们需要完整消费端构建 / TSAN 构建 / OpenSSL 互操作环境，耗时较长）。
- MSVC 腿不可用。
