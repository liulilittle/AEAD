# SP218 — 四个交叉目标从"只构建"变成"模拟执行"

**日期：** 2026-11-08
**主机：** AMD Ryzen 9 7945HX，gcc 13.3.0 / clang 18.1.3
**范围：** 新增 `scripts/qemu-cross-suite.sh`，`scripts/build-all.sh` 接线；产品源码零改动。

## 缺口

`scripts/maincross.sh` 会为 riscv64 / loongarch64 / ppc64le / mips64 建库与测试，
`scripts/build-all.sh` 会让 aarch64 的 ctest 走 qemu（`build-wsl.sh:165-167`），
`scripts/build-s390x-endian.sh` 会跑 s390x 全套 —— 但上面四个架构的测试**从未被执行**。
它们的 ISA 加速内核（VSX/VC、LSX/LASX、MSA、RVV/Zkn）、字长假设、大端字节序
因此在任何测试里都不可失败，"全平台硬件加速"只剩链接检查。

证据：`grep -c 'qemu-riscv64\|qemu-loongarch64\|qemu-ppc64le\|qemu-mips64'` 在
`memory.md` / `process.md` 为 0，`plan.md` 为 1（SP103 的一次性 `qemu-riscv64 12/12`）。

## 执行结果（排除 pq_slhdsa，理由见下）

| 架构 | qemu CPU 模型 | 结果 | 耗时 |
| --- | --- | --- | --- |
| riscv64 | `rv64,v=true,zksed=true,zkn=true,zknh=true` | 98/98 PASS | 16 s |
| ppc64le | `power9` | 98/98 PASS | 14 s |
| loongarch64 | `la464` | 98/98 PASS | 137 s |
| mips64 | `Loongson-3A4000` | 98/98 PASS | 25 s |
| aarch64 | 工具链未指定（qemu 默认） | 102/102 PASS | — |

`pq_slhdsa` 被排除：一次 s-variant 签名约 10^9 周期，原生 426 s、模拟下跑不完
（`tests/pq/CMakeLists.txt:30-36` 已为 s390x 记录同一事实并改用 `test_pq_slhdsa_be`）。

## 执行是真的，不是"跳过后报绿"

- 命令行实证：`Test command: /usr/bin/qemu-riscv64 "-L" "/usr/riscv64-linux-gnu" "-cpu" "rv64,v=true,zksed=true,zkn=true,zknh=true" …/test_soft_aes`，
  且 `harness: 9 run, 9 passed`。
- 派发正向证据（`digest_gate_matches_cpu` 打印）：
  - `gate: ppc-sha requested for SHA-256 -> ppc-sha (isa_present=1 auto=0)`
    —— `auto=0` 是接口约定：ppc-sha 的单流入口做 4x 冗余，故意不进 auto（见
    `tests/digest/test_digest_dispatch.c:1371` 与 `1370-1400` 的 `auto_by_contract`）。
  - `gate: riscv-zkn requested for SHA-256 -> riscv-zkn (isa_present=1 auto=1)`
  - `gate: riscv-zkn-sha512 requested for SHA-512 -> riscv-zkn (isa_present=1 auto=1)`
  - `gate: s390x-kimd-sha512 requested for SHA-512 -> s390x-kimd (isa_present=1 auto=1)`
  - `gate: s390x-kimd requested for SHA-256 -> soft (isa_present=0 auto=1)`
    —— qemu 默认 s390x CPU 没有 KIMD-SHA256 能力位，库正确地没有启用它。
  - aarch64 自动选中 `armce`（ARMv8 crypto）用于 SHA-256。
  即：这些不只是"程序没崩"，而是"对应的硬件内核在该 CPU 上被真正选中并跑通了 KAT"。

## 新增门禁 `scripts/qemu-cross-suite.sh`

- 在**已配置**的交叉构建上跑 ctest，模拟器从构建自身的 `CMAKE_TOOLCHAIN_FILE`
  读取（toolchain 用普通变量设置 `CMAKE_CROSSCOMPILING_EMULATOR`，不落 CMakeCache），
  读不到即 `exit 3` —— 否则在有 binfmt_misc 的机器上测试会以**默认 CPU 模型**静默运行，
  绿得毫无意义。
- 默认 `--exclude pq_slhdsa`，理由写进脚本头；`--exclude ''` 可跑全部。
- 单一判定：`RESULT: PASS -- <arch>: N/N tests executed and passed`。
- `--selftest` 用 7 个合成摘要驱动判定逻辑（内部逻辑，不需要构建）。

**变异测试**（4 个，全红后逐字节还原）：

| 变异 | 结果 |
| --- | --- |
| `pct` 判定忽略 | 4 个用例转红 |
| `rc` 判定忽略 | 1 个用例转红 |
| "无摘要"当通过 | 2 个用例转红 |
| 删掉失败清单 grep | 1 个用例转红 |

最后一条最初**存活**：补 `fail-list-printed` 用例时发现实现里真有 bug ——
ctest 用 TAB 缩进失败清单，而 `grep -E '^ *[0-9]+ - '` 只允许空格，清单实际从不打印。
改为 `^[[:space:]]*[0-9]+ - `。

## 接线

`scripts/build-all.sh` 新增阶段 11：对四个架构，若 `qemu-<arch>` 存在且
`build-deliver-<arch>/CMakeCache.txt` 存在则跑，否则打印跳过原因；`--quick` / `--no-qemu`
跳过。头部阶段表同步更新。

## 残余（未验证）

- aarch64 早先一次 `ctest -j8`（**含** pq_slhdsa）出现 8 个 `SIGHUP`；随后 3 次
  运行（排除 pq_slhdsa）全绿，未复现。推测为资源竞争，**未验证**。
- 这些是 qemu 模拟，不是真机：不提供墙钟加速比（D-393 的老限制依旧）。
- `sp4_kat` / `sp4_decrypt` 在各架构上 12/12 通过，但那是 KAT 正确性，不是性能。

## 复现

```
bash scripts/qemu-cross-suite.sh --build-dir build-deliver-riscv64 --log build/sp218-suite-riscv64.log
bash scripts/qemu-cross-suite.sh --build-dir build-deliver-ppc64le
bash scripts/qemu-cross-suite.sh --build-dir build-deliver-loongarch64
bash scripts/qemu-cross-suite.sh --build-dir build-deliver-mips64
bash scripts/qemu-cross-suite.sh --build-dir build-deliver-aarch64
bash scripts/qemu-cross-suite.sh --selftest
```
