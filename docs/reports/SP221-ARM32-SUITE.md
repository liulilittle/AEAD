# SP221 — arm32 的 NEON 内核此前也从未执行（SP218 漏掉的第五个架构）

**日期：** 2026-11-08
**主机：** AMD Ryzen 9 7945HX，gcc 13.3.0，qemu-arm + `/usr/arm-linux-gnueabihf`
**范围：** `scripts/build-all.sh` 阶段 11 的架构列表（arm32 加入）；无产品代码改动。

## 缺口

SP218 补上了 riscv64 / loongarch64 / ppc64le / mips64 的模拟执行，但 **arm32 被漏掉**：
`build-deliver-arm32` 早已存在，且工具链文件本身就声明了模拟器
（`CMAKE_CROSSCOMPILING_EMULATOR = qemu-arm;-L;/usr/arm-linux-gnueabihf`，
`[READ:build-deliver-arm32/CMakeCache.txt]`），sysroot 也在
（`ls -d /usr/arm-linux-gnueabihf` 命中）。也就是说这是**能跑而没跑**，
不是环境缺失。arm32 恰恰是 NEON / ARMv8-crypto 内核最密集的目标之一。

## 执行结果

```
$ bash scripts/qemu-cross-suite.sh --build-dir build-deliver-arm32
== arm32: suite under qemu-arm (qemu-arm;-L;/usr/arm-linux-gnueabihf)
== exclude: pq_slhdsa  jobs: 8
RESULT: PASS -- arm32: 99/99 tests executed and passed
```

`build/sp221-arm32.log`。

## 执行是真的（不是软实现空过）

- 构建里确实包含 ARM 侧内核目标，共 **184** 个 `*arm*` 目标文件，含
  `aes_ce.c.o`、`ghash_pmull.c.o`、`gcm_ce.c.o`、`chacha20_neon.c.o`、
  `aria_neon.c.o`、`camellia_neon.c.o`、`idea_neon.c.o`、`poly1305_neon.c.o`、
  `pq_mlkem_neon.c.o`、`pq_keccakf1600_neon.c.o` —— 99/99 通过的套件链接的就是这些对象。
- 派发证据（`digest_gate_matches_cpu` 打印）：
  - `gate: shani requested for SHA-256 -> armce (isa_present=0 auto=1)`
    —— 请求 x86 的 SHA-NI，落地到 **armce**（ARMv8 crypto）：跨架构回退正确，
    且说明该 CPU 报告了 crypto 扩展并被真正选中；
  - `gate: avx2 requested for SHA-512 -> soft (isa_present=0 auto=1)`
    —— 请求 AVX2 得到 soft，没有错误启用。
- 该树没有 `sp4_*` 测试（`ctest -N -R sp4` → Total Tests: 0），故 sp4 家族在 arm32
  不构成覆盖；覆盖来自 digest/modes/aead 等全套。

## 接线

`scripts/build-all.sh` 阶段 11 的列表改为
`arm32 riscv64 loongarch64 ppc64le mips64`，因此 arm32 也进入常规模拟执行。

## 顺带尝试并放弃的轴（如实记录）

本机 `gcc -m32` 可用（`m32 link OK`），尝试配置 x86-32 原生构建：
`cmake -DCMAKE_C_FLAGS=-m32 … -B build-x86-32` 成功，但探测输出是
`aead: processor='x86_64' … x86_64=ON`，即 **架构宏仍是 x86_64 而字长是 32 位**。
这不是受支持的配置（项目的 32 位目标是 arm32，通过工具链文件显式选择），
继续构建只会得到"配置自相矛盾"的失败，不是缺陷。已删除该构建目录，
不作为结论，也不修改代码去迎合一个未支持的配置（C7：禁止投机功能）。

## 残余（未验证）

- arm32 的墙钟性能未测（模拟器不给加速比，D-393 同一限制）。
- qemu-arm 的默认 CPU 模型未显式指定（工具链未带 `-cpu`），因此"哪些 NEON 指令
  真正被执行"只能由 armce 派发证据间接说明，逐指令覆盖**未验证**。

## 复现

```
bash scripts/qemu-cross-suite.sh --build-dir build-deliver-arm32 --log build/sp221-arm32.log
cd build-deliver-arm32 && ctest -V -R digest_gate_shani
find build-deliver-arm32 -path '*arm*' -name '*.o' | wc -l
```
