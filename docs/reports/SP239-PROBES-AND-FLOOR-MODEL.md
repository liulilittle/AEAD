# SP239 — `scripts/probes/` 与 floor-model 的可执行性清点

## 目标

SP238 确认 124 个注册测试全部有执行证据。本轮清点**非测试的可执行产物**：
`scripts/probes/` 的 5 个探针、`scripts/floor-model/` 的模型脚本，以及
它们与 `perf-floor-gate.sh` 的文档声明是否仍然一致。

## 一、`scripts/probes/`：5/5 编译并运行通过

| 探针 | 编译 | 运行 | 与文档的一致性 |
|---|---|---|---|
| `sha3-permutation-probe.c` | OK | EXIT=0 | 实测 **BMI 504.28 ticks/perm**、avx512 784.25；floor-model 文本记的 SP215 区间 **491–538（median 493）**，本次落在区间内 |
| `sm4-block-entries-probe.c` | OK | EXIT=0 | 输出与探针头记录的"单块入口 18.218 cpb / 8 块 2.396"同类结论（本机输出 SM4-GCM 0.910 cpb 等） |
| `sm4-cbc-chain-probe.c` | OK | EXIT=0 | 结论"CBC 每步只能用一个 lane，唯一下限是一次块加密延迟"与头部一致 |
| `sm4-ctr-floor-probe.c` | OK | EXIT=0 | **9.58 cyc/block = 0.5986 cpb**，模型 10.63 cyc/block，delta **-9.9%**（模型在下限之上，符合 `SLOW`/floor 语义） |
| `sm4-round-cost-probe.c` | OK（`-mavx512vl` 必需） | EXIT=0 | 16.6 周期/轮、sbox+L() 占 59%，与头部"round 已在指令延迟下限"一致 |

**关键点**：`sm4-round-cost-probe.c` 的头部**明确写了** `_mm_rol_epi32` 需要
`-mavx512vl`，否则 gcc 报 "target specific option mismatch"、并且
`.opencode/tmp/` 里的旧二进制会**静默**被运行（D-317 家族）。本轮第一次尝试
就踩了这个坑（少了 `-mavx512vl`），按文档补上后通过。

## 二、`scripts/floor-model/`：5/5 Python 脚本 + 1 个 C 微基准全部可运行

| 脚本 | EXIT |
|---|---|
| `aes128gcm_arm.py` | 0 |
| `aes128gcm_x86.py` | 0 |
| `arm_costs.py` | 0 |
| `sha512_floor.py` | 0 |
| `x86_costs.py` | 0 |
| `x86_microbench.c`（需 `-march=native -maes`） | 编译 0 / 运行 0 |

`scripts/check-floor-model.py` 存在，且 `floor_model` ctest 在**每棵树**都注册；
本轮在 `build/wsl-release-native` 实跑 **1/1 Passed**。

## 三、文档一致性的现场复核

`sha3-permutation-probe.c` 是 floor-model 文本引用的关键证据（sha3-256/512 的
4.3800 / 8.2800 两个下限都从它推导）。本次实跑：

```
avx512     784.25 TSC ticks/perm
bmi        504.28 TSC ticks/perm
sha3-256 floor 4.3800 -> implies 595.68 TSC ticks/perm
sha3-512 floor 8.2800 -> implies 596.16 TSC ticks/perm
```

- 两个 floor 隐含的 perm 成本（595.68 / 596.16）**彼此只差 0.08%**，这正是
  floor-model 文本声称的"两个下限共享同一设计点"。
- 探针实测 BMI 504.28，低于隐含值 → 与 SP215 记录的"内核现在比设计点更快、
  floor 高出约 6.2%/9.56%"一致，**不是回归**。
- SP215 记录的四次运行为 491.35 / 491.74 / 493.38 / 500.23 / 538.45（median 493），
  本次 504.28 落在同一带内（不同负载/时段）。

## 四、其余可执行产物的分类

30 棵树里共 **101 个非测试 ELF 可执行文件**：
- **45 个**是本审计自己的临时探针（`sp###_*`、`*_probe`、`probe-*` 等），
  已由各自 SP 报告覆盖；
- **56 个**是 CMake 目标的正常产物（`bench_*`、`aead_perf_bench`、`async_*`、
  `tls*_interop`、`ossl_oracle`、`stress_*`、`qemu_smoke_*`、`verify_kats` 等）。

其中 `bench_*` / `stress_*` 由 `build-perf-usability.sh`（SP235 已跑通）与
`qemu-cross-suite.sh`（SP218）覆盖；`stress_*` 明确"故意不注册 ctest"
（`tests/pq/CMakeLists.txt` 注释），理由是要跑 60000 轮且基准只在安静机器上有意义。

## 未验证

- `bench_*` / `stress_*` 未在本轮逐个实跑（它们的语义是性能/压力，不是正确性；
  `build-perf-usability.sh` 与 `qemu-cross-suite.sh` 已覆盖其可运行性）。
- `scripts/probes/` 的结果是**本机、本时段**的读数，未做跨机器/跨时段稳定性分析。
