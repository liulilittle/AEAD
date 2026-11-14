# SP223 — 三棵"能力变体"树首次执行；能力缺失轴与谎报能力的红证

**日期：** 2026-11-08
**主机：** AMD Ryzen 9 7945HX，qemu-riscv64 / qemu-loongarch64
**范围：** 执行三棵 NEVER-RUN 变体树；更正一处已过时的源码注释（`src/sp4/loongarch64_lasx.c`）。

## 一、三棵变体树从未执行，现已执行

| 树 | 编译期宏 | 重建 | 套件 |
| --- | --- | --- | --- |
| `build-rv-rvv-nocpu` | `-DAEAD_RVV_NO_CPUINFO=1` | 0 error | **98/98 PASS** |
| `build-rv-zkn-nocpu` | `-DAEAD_ZKN_NO_CPUINFO=1` | 0 error | **98/98 PASS** |
| `build-la-lasx-nohw` | `-DAEAD_LASX_NO_HWCAP=1` | 0 error | **98/98 PASS** |

## 二、语义纠正：这些宏不是"隐藏能力"，而是"无探针时信任构建 ISA"

我最初把 `AEAD_*_NO_CPUINFO` 读成"隐藏能力"，实测立刻推翻：`build-rv-zkn-nocpu`
里 `gate: riscv-zkn requested for SHA-256 -> riscv-zkn (isa_present=1 auto=1)` ——
门控仍然是**开**的。读源码确认：

```c
#if defined(__linux__) && !defined(AEAD_ZKN_NO_CPUINFO)
        /* read /proc/cpuinfo */
#else
        /* No runtime probe available; trust the build ISA. */
        found = AEAD_RV_ZKN | AEAD_RV_ZKSED | AEAD_RV_ZKSH | AEAD_RV_ZKNH;
#endif
```

`AEAD_LASX_NO_HWCAP` 的注释同样写着 "Test-only: trust the build ISA … so the vector
kernel executes in an environment whose HWCAP does not advertise LASX"。

所以这三棵树的用途是**相反方向**：在模拟环境里强制让 ISA 内核被执行，从而验证它算得对。
证据是 `sp4_kat` 的记账行（三个变体都是这个形状，12/12 通过）：

```
sp9_credit aes_encrypt_block  gate=1 d_best=1 d_soft=0
sp9_credit aes_decrypt_block  gate=1 d_best=1 d_soft=0
sp9_credit aes_ctr            gate=1 d_best=1 d_soft=0
sp9_credit aes_cbc_encrypt    gate=1 d_best=1 d_soft=0
sp9_credit aes_cbc_decrypt    gate=1 d_best=4 d_soft=0
sp9_credit chacha20_xor       gate=1 d_best=1 d_soft=0
```

`d_best>=1 && d_soft==0` 是 `CHECK_SLOT` 的硬断言：**ISA 内核被记账，portable 内核一步没动**
——即"向量内核真的跑了"，不只是"字节对得上"。

## 三、真正的"能力缺失"轴（riscv）：无 SIGILL、正确回退

同一份 `build-deliver-riscv64` 二进制，只换 qemu 的 CPU 模型：

```
$ AEAD_GATE_TIER=riscv-zkn qemu-riscv64 -L /usr/riscv64-linux-gnu -cpu rv64 \
      tests/digest/test_digest_dispatch --filter digest_gate_matches_cpu
gate: riscv-zkn requested for SHA-256 -> soft (isa_present=0 auto=1)
[       OK ] digest_gate_matches_cpu          rc=0

$ ... -cpu rv64,zksed=true,zkn=true,zknh=true ...
gate: riscv-zkn requested for SHA-256 -> riscv-zkn (isa_present=1 auto=1)   rc=0
```

CPU 不含 Zkn 时：能力判定为 0、自动派发落到 soft、**没有非法指令**。这是"能力缺失"轴
的正向证据。

## 四、谎报能力的红证（决定性）

把 `aead_riscv_zkn_available()` 改成恒报"四种 Zkn 全有"（并让 `/proc/cpuinfo` 探测短路），
在**没有 Zkn** 的 `-cpu rv64` 上跑 `digest_kat`：

```
[ RUN      ] digest_sha2_fips180
Illegal instruction (core dumped)        rc=132
```

恢复源码、重建后同一 CPU、同一二进制：`rc=0`（`MUTATION RESULT: PASS`）。
含义有三层：① 能力门控确实是"不执行非法指令"的唯一屏障；② `digest_kat` 对该谎报是承重的；
③ qemu 的 `-cpu rv64` 确实不含 Zkn（否则不会 SIGILL）。

注：第一次针对 LASX 的变异（让派发忽略门控）**存活**，原因是此环境里 la464 的 gate 恒为 1，
"gate 关闭"的场景根本不存在 ⇒ 变异不可观测。这不是假测试，是环境缺少该场景，已记录。

## 五、顺带查清的两件事

1. **`-cpu la132` 不可用**：连 `tests/smoke/test_smoke` 都 `Segmentation fault (rc=139)`。
   是我们的代码吗？不是——最简单的前置用例也崩，属 qemu 的 la132 模型/系统调用问题。
2. **源码注释已过时**：`src/sp4/loongarch64_lasx.c` 原写 "qemu-loongarch64 does not
   advertise LASX"，实测 la464 下 `gate=1`（LASX 是**被**通告的）。已在原处更正并写明
   实测结论（la464 上该宏不改变行为；la132 无法运行），两个 loongarch 树重建 0 error/0 warning，
   `sp4_kat` 仍 100% 通过。

## 复原

```
for d in build-rv-rvv-nocpu build-rv-zkn-nocpu build-la-lasx-nohw; do
    cmake --build "$d" -j16
    bash scripts/qemu-cross-suite.sh --build-dir "$d"
done
AEAD_GATE_TIER=riscv-zkn qemu-riscv64 -L /usr/riscv64-linux-gnu -cpu rv64 \
    build-deliver-riscv64/tests/digest/test_digest_dispatch --filter digest_gate_matches_cpu
python3 .opencode/tmp/sp223_mut3.py
```

## 残余（未验证）

- 另外 6 棵 NEVER-RUN 树仍未执行（`build-ssl3-aarch64`、`build-rv-sha`、`build-sha-ppc64le`、
  `build-sha-s390x`、`build-tls10`、`build-mut`）。
- loongarch 侧**没有**可用的"gate 关闭"场景（la464 通告 LASX、la132 不可运行），该方向的
  回退正确性只能靠 riscv 的同类证据类比，**未在 loongarch 上直接验证**。
