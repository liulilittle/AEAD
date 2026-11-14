# SP241 — SVE2 SHA-256 内核直接 KAT

日期：2026-11-14
驱动：`.opencode/sp241-recovery/run_sp241_checks.sh`

## 结果

```
ALL SP241 CHECKS GREEN
```

| 步骤 | 内容 | 结果 |
| --- | --- | --- |
| 1/6 | `apply_sp241.py` 幂等落地（4 入口注册） | 三动作 SKIP（已存在） |
| 2/6 | aarch64 交叉树 configure + build | clean |
| 3/6 | 4 个 ctest 入口 | 4/4 Passed |
| 4/6 | objdump SVE 指令证据（`sve2_kernels.c.o`） | **320** SVE 助记符 |
| 5/6 | 变异红→绿（SIG0 rotr 11→6） | RED → restore GREEN |
| 6/6 | native build-deliver C0 + perf-floor-gate | 68/68 + `SUMMARY: PASS` |

## 4 个 ctest 入口

| 入口 | 环境 | 说明 |
| --- | --- | --- |
| `arm_sve2_sha256` | 默认 | 直接 KAT |
| `arm_sve2_sha256_force_sve` | `QEMU_CPU=max` + `AEAD_SVE2_TEST_REQUIRE=1` | 强制 SVE2 路径 |
| `arm_sve2_sha256_no_sve_cpu` | `QEMU_CPU=cortex-a53` | 无 SVE2 回退 |
| `arm_sve2_sha256_gate_closed` | `AEAD_ARM_DISABLE_SVE2=1` | gate 关闭 |

## 内核与编译

- 内核：`src/arm/sve2_kernels.c`（`aead_arm_sve2_sha256_blocks`）
- 编译选项：`-march=armv8.2-a+crypto+sve2`（CMakeLists per-file）
- objdump 助记符：`xar` / `revb` / `ld1w` / `st1w` / `ptrue` / `movprfx` / `whilelo`（真实助记符无 `sv` 前缀）

## 修复记录（轮次 396）

1. **STEP4**：grep 模式由 ACLE 名（`svxar` 等）改为真实架构助记符（`xar|revb|ld1w|st1w|ptrue|movprfx|whilelo|sel...`），排除标量通用 `add/eor/lsr`。
2. **STEP6**：`cd build-deliver` 后执行 `scripts/perf-floor-gate.sh` 的相对路径 bug → 加 `cd "$ROOT"`；`--allow-known-gap`；grep `SUMMARY: PASS`。

资产 sha256（第 7 次同步）：

| 资产 | sha256 |
| --- | --- |
| `run_sp241_checks.sh` | `66ae43c1bc6440db4d73ee496a5f100a6f5f3152257944498755b905ab6216ab` |
| `apply_sp241.py` | `4207e35d604e76cb13dadd11d3a68ff4d5a6db889425c2e7d0be28cda9c3eb70` |
| `test_arm_sve2_sha256.c` | （见 `.opencode/sp241-recovery/`） |
| `README.md` | `b65284f190c29b6f421024c6ecd872895f8a79fb856cb26744a202e0ad9b696c` |

## 诚实边界

- SVE2 为 `qemu-aarch64 -cpu max` 模拟（**非真硅片**）；真实硅片 SVE2 未验证。
- `sha-512` 为文档化 known-gap（perf-floor-gate `--allow-known-gap`）。
- 真硅片 R12/TVLA-perf、真机 ASan/TSan-MTE、真物理盘掉电、多节点 L2-L4 未验证。
