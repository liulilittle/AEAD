# SP225 — auto=0 的加速内核从未被任何测试执行

## 症状

SP224 首次执行 `build-sha-ppc64le`（`-mcpu=power8 -maltivec -mvsx`，qemu power9）后，
对 `src/sp4/ppc64le_sha.c` 的第一个 SHA-256 轮常数做单点变异：

```
0x428a2f98u -> 0x428a2f99u
```

**全部 ctest 仍绿**（`digest_kat` rc=0）。该内核被编译、被链接、被导出，却没有任何
测试执行它。

## 根因

`ppc-sha` 的 `auto_by_contract = 0`：单流入口做 4 倍冗余工作，所以按契约不参与自动
选择。KAT 只在自动派发下运行 ⇒ VSX SHA-256 内核**零覆盖**。

决定性实验（同一二进制，仅切换 `AEAD_DIGEST_BACKEND`）：

| 环境 | 基线 | 变异后 |
|---|---|---|
| `AEAD_DIGEST_BACKEND=ppc-sha` | 10 run / 10 passed | **rc=1，`FAIL ... got == want`** |
| `AEAD_DIGEST_BACKEND=soft` | 10 run / 10 passed | rc=0 |

即：KAT **确实能覆盖**该内核，但只有强制后端时才覆盖。证据：
`.opencode/tmp/sp225_probe.sh`、`build/sp225-mut-x86.log`、`build/sp225-mut-*.log`。

同一盲区在 x86 上同样存在（`avx512`、`blake2-avx2`、`md5-avx2` 均为 `auto=0`），
且 `riscv-zkn` 因 `auto=1` 不受影响——变异时自动 KAT 直接变红（记录为对照）。

## 修复

1. **`tests/digest/tier_probe.h`（新增）**：把 tier → (impl, alg, ISA, auto_by_contract)
   的映射表集中为 `aead_tier_expect_lookup()`。原先该知识只存在于
   `test_digest_dispatch.c` 的 `digest_gate_matches_cpu` 内。
2. **`tests/digest/test_digest_dispatch.c`**：改用共享头（删除 5025 字符内联副本）。
   等价性证据：改造前后 11 个 `digest_gate_*` 用例的 verbose 输出 **diff 完全一致**
   （`.opencode/tmp/sp225-gate-before.txt` vs `-after.txt`）。
3. **`tests/digest/test_digest_kat.c`**：新增 `digest_kat_forced_backend` 用例，
   断言「显式请求 + ISA 可用 ⇒ 该 tier 必须被选中」/「ISA 不可用 ⇒ 必须不选中」。
4. **`tests/digest/CMakeLists.txt`**：按架构注册 `digest_kat_<tier>`，
   **运行整个 KAT 二进制**（不是 `--filter`），使全部 KAT 向量在该内核上重算：
   x86 → `avx512`、`blake2-avx2`、`md5-avx2`；
   ppc64le → `ppc-sha`；s390x → `s390x-kimd`、`s390x-kimd-sha512`；
   riscv64 → `riscv-zkn`、`riscv-zkn-sha512`。

## 变异测试（三处，均红→绿）

| 树 | 变异 | 旧 `digest_kat`（自动） | 新 `digest_kat_<tier>` | 恢复后 |
|---|---|---|---|---|
| `build-sha-ppc64le` | `ppc64le_sha.c` 轮常数 | PASS（盲区） | **FAIL rc=8** | 两者 PASS |
| `build-rv-sha` | `riscv64_zkn.c` 轮常数 | FAIL rc=8（auto=1 本就可见） | **FAIL rc=8** | 两者 PASS |
| `build-deliver` | `sha3_avx512.c` 轮常数 | PASS（盲区） | **FAIL rc=8** | 两者 PASS |

x86 侧证据：`build/sp225-mut-x86.log`（`MUTATION RESULT: PASS`）。

## 运行证据

| 树 | 结果 |
|---|---|
| `build-deliver`（gcc） | 124/124（原 121 + 3 个新 KAT） |
| `build/wsl-release-native-clang` | 124/124，0 warning |
| `build-sha-ppc64le` | 100/100 |
| `build-sha-s390x` | 101 项；并行时 12 项 `SIGHUP`（已知 qemu 并行伪影，D-464），串行重跑 **12/12 PASS** |
| `build-rv-sha` | 101 项；同上 12/12 串行 PASS |
| aarch64 / arm32 / mips64 / loongarch64 / s390x | 重建 0 error / 0 warning |

s390x 的新用例同时覆盖两种分支：`s390x-kimd`（qemu 不宣告 SHA-256 KIMD 位 →
`isa_present=0`，断言未选中）与 `s390x-kimd-sha512`（宣告 fc=3 → 选中）。

## 偏差与纠正（本轮内发现）

- **偏差**：一次被中断的运行把 `src/x86/sha3_avx512.c` 留在变异态
  （`0x0000000000000002ull`），且脚本自建的备份捕获的正是被污染的文件
  （`sha256` 相同），直接「恢复备份」会固化错误。
- **纠正**：以仓库内独立参考 `src/x86/sha3_bmi.c` 的同名 Keccak 轮常数表为权威，
  逐字节比对两表一致后写回 `0x0000000000000001ull`；删除被污染备份，重跑变异取得
  干净红/绿证据。另修正探针脚本第 67 行标签反转（`'PASS' if rc else 'FAIL'`）。

## 未验证

- MSVC 腿（本机无 cl.exe）；aarch64-clang 交叉阶段。
- s390x 侧未做内核级变异（该树的 KIMD 内核输出正确性已由强制 KAT 覆盖，
  但「谎报门控导致选中不可执行内核」的 riscv 侧证据（SP223）不能直接外推）。
