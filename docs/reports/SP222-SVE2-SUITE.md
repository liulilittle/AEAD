# SP222 — SVE2 构建树从未执行：内核正确性与门控首次被验证

**日期：** 2026-11-08
**主机：** AMD Ryzen 9 7945HX，aarch64-linux-gnu-gcc + qemu-aarch64
**范围：** 仅执行与验证（`build-sve2`），无产品代码改动。

## 缺口（数据驱动地找出来的）

枚举磁盘上所有 `CMakeCache.txt`，检查各自的 `Testing/Temporary/LastTest.log`：

| 树 | LastTest | 说明 |
| --- | --- | --- |
| `build-sve2` | **无** | aarch64 + `-march=armv8.2-a+sve2`，SVE2 内核 |
| `build-rv-rvv-nocpu` / `build-rv-zkn-nocpu` / `build-la-lasx-nohw` | 无 | 硬件关闭变体 |
| `build-sha-ppc64le` / `build-sha-s390x` / `build-rv-sha` | 无 | 单算法变体 |
| `build-ssl3-aarch64` / `build-tls10` / `build-mut` | 无 | 其它 |

`build-sve2` 最要紧：它编译 `src/arm/sve2_kernels.c`（`-march=armv8.2-a+sve2`），
而 `CMakeLists.txt:634-637` 明确写着 —— 在没有 SVE2 的 CPU 上直接调用
`aead_arm_sve2_chacha20` / `aead_arm_sve2_sha256_blocks` 会 **fault**。也就是说
这棵树存在的全部意义就是验证"SVE2 已发布且门控成立"，而它一次都没跑过。

## 执行

原工具链未指定 `-cpu`，而 SVE2 需要支持的 CPU 模型；显式指定后重配：

```
cmake -S . -B build-sve2 -DCMAKE_CROSSCOMPILING_EMULATOR='qemu-aarch64;-L;/usr/aarch64-linux-gnu;-cpu;max'
cmake --build build-sve2 -j16          # 0 error / 0 warning
bash scripts/qemu-cross-suite.sh --build-dir build-sve2
```

```
== sve2: suite under qemu-aarch64 (qemu-aarch64;-L;/usr/aarch64-linux-gnu;-cpu;max)
RESULT: PASS -- sve2: 102/102 tests executed and passed
```

## SVE2 专项（三个注册用例）

```
$ ctest -V -R sve2
67: arm_sve2_chacha20
    [ OK ] sve2_kernel_rfc8439_block
    [ OK ] sve2_kernel_matches_neon
    [ OK ] dispatch_slot_is_the_gated_entry
    [ OK ] dispatch_matches_neon_at_every_length
    [ OK ] dispatch_matches_public_api
    [ OK ] gate_agrees_with_auxv
    [ OK ] hidden_gate_falls_back_to_neon
    harness: 7 run, 7 passed, 0 failed, 0 filtered out
68: arm_sve2_chacha20_gate_closed   "SVE2 not advertised; kernel KAT skipped"
69: arm_sve2_chacha20_no_sve_cpu    （AEAD_SVE2_TEST_HIDE=1 隐藏 HWCAP2_SVE2）
```

要点：第 67 项在**真有 SVE2** 的 CPU 上跑内核（RFC 8439 绝对参考 + 与 NEON 差分 +
各长度切换点）；68/69 用 `AEAD_SVE2_TEST_HIDE=1` 在进程内遮蔽 `HWCAP2_SVE2`，
验证**门控关闭时回退到 NEON**。这两侧都通过，才叫"SVE2 已发布"。

## 门控变异（证明测试不是空转）

把 `aead_arm_sve2_available()` 改成恒 `return 1`（谎称永远有 SVE2）：

```
FAIL tests/arm/test_arm_sve2_chacha20.c:319: aead_arm_sve2_available() == expect
  [ FAILED ] gate_agrees_with_auxv
FAIL tests/arm/test_arm_sve2_chacha20.c:346: aead_arm_sve2_available() == 0u
  [ FAILED ] hidden_gate_falls_back_to_neon
2/3 Test #68: arm_sve2_chacha20_gate_closed ...***Failed
```

恢复后重建并重跑：`rc=0`，sha256 与基线一致（`3d7538dc…`）。
结论：**门控是被真实检查的** —— 谎报能力会被立刻抓住，而不是"测试照绿"。

## 为什么没有接线到 build-all

`build-sve2` 是**变体构建**：需要 `-march=armv8.2-a+sve2` 与一个带 SVE2 的 qemu CPU 模型。
把它塞进通用阶段会让阶段依赖"某个特定 CPU 模型"，而这属于按需验证而不是常规回归
（常规的是 `build-deliver-aarch64`，已在阶段 10）。所以只记录命令，不加阶段——
加一个 `--cpu` 开关去迎合单一变体会是投机功能（C7）。

## 残余（未验证）

- 另外 8 棵 NEVER-RUN 树（`build-rv-rvv-nocpu`、`build-rv-zkn-nocpu`、`build-la-lasx-nohw`、
  `build-sha-ppc64le`、`build-sha-s390x`、`build-rv-sha`、`build-ssl3-aarch64`、`build-tls10`）
  仍未执行，其中前三棵是"硬件关闭"变体，价值较高。
- qemu 的 `-cpu max` 是**模拟**的 SVE2，不给墙钟性能（D-393 同一限制）。

## 复现

```
cmake -S . -B build-sve2 -DCMAKE_CROSSCOMPILING_EMULATOR='qemu-aarch64;-L;/usr/aarch64-linux-gnu;-cpu;max'
cmake --build build-sve2 -j16
cd build-sve2 && ctest -R sve2 --output-on-failure
python3 .opencode/tmp/sp222_mut.py
```
