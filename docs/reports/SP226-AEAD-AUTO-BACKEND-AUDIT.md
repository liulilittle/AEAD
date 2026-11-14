# SP226 — AEAD 侧无 auto=0 盲区；一处与实测相反的注释

## 问题

SP225 在 **digest** 侧发现 `auto=0` 的 tier 从不自动选中 ⇒ 内核零覆盖。
本轮追问：**AEAD / 密码侧**是否存在同型盲区（内核被编译、被链接、被导出，
但从不执行）？

## 方法

对每棵树用**该树工具链的编译器**把探针链到该树的 `libaead.a`，再用该树的
模拟器运行，打印 `aead_backend_best()` 与全部 12 个后端的
`compiled/avail`（`.opencode/tmp/sp226_probe.c`、`sp226_run_probe4.sh`）。

## 结论一：AEAD 侧没有 auto=0 盲区（否定结果，已取证）

| 树 | `BEST=` | 硬件后端 compiled/avail |
|---|---|---|
| `build-deliver`（x86） | `gfni` | gfni/avx512/vaes/avx2/aesni 全 1/1 |
| `build-deliver-aarch64` | `arm-ce` | arm-ce 1/1 |
| `build-deliver-arm32` | `arm-ce` | arm-ce 1/1 |
| `build-deliver-riscv64` | `riscv64` | riscv64 1/1 |
| `build-deliver-ppc64le` | `ppc64le` | ppc64le 1/1 |
| `build-deliver-s390x` | `s390x` | s390x 1/1 |
| `build-deliver-mips64` | `mips64` | mips64 1/1 |
| `build-deliver-loongarch64` | `loongarch` | loongarch 1/1 |

代码侧一致：`aead_cpu_pick_best()`（`src/core/aead_cpu.c:640-655`）的顺序表
包含全部已编译后端，所以每个平台都会落到自己的硬件后端，KAT/parity 因此
覆盖该后端。**与 digest 侧不同，这里不需要强制后端的补充用例。**

## 结论二：`MD5_AVX2` 的头注释与实测相反（真实缺陷，已修）

`src/core/aead_digest_internal.h` 原文声称：

> MD5_AVX2 ... the single-stream entry point is a scalar fallback ...
> **Nothing selects this id today**

实测相反：

```
dispatch: MD5         -> md5-avx2          （无 override，自动派发）
[ RUN      ] digest_auto_selection_liveness
[       OK ] digest_auto_selection_liveness
```

`digest_auto_selection_liveness`（`tests/digest/test_digest_dispatch.c:304-305`）
断言 AVX2 存在时 `pick_impl(MD5) == MD5_AVX2`。`src/soft/digest_api.c:443-452`
也明确写着该 tier **参与自动选择**并给出设计理由。

已把注释改为与实测一致（单流内核把链接值留在寄存器里；x4/x8 向量内核需要
本树未暴露的 batch API）。**行为未改**——改的是被实测证伪的陈述。

## 结论三：同型怀疑的两处，实测均为否定（避免误改）

- **Camellia GFNI-512**：`camellia_gfni512_rejects_invalid_arguments` +
  `camellia_gfni512_ladder_is_walked`（断言 64/63 块 = 1 组、128 = 2 组、
  96 = 1 组）已覆盖，无需新增。
- **IDEA**：`src/soft/idea_soft.c:472-492` 分派到 avx512/avx2/neon，
  `test_idea` 用 `aead_idea_pad_calls` 计数器驱动，覆盖成立。

## 变异测试

```
基线：digest_dispatch PASS
变异（#if 0 掉 md5-avx2 的 auto 分支，src/soft/digest_api.c:453-455）
  → digest_dispatch FAIL rc=8
  → [ FAILED ] digest_auto_selection_liveness (1 failed check(s))
  → dispatch: MD5 -> soft
恢复（sha256 与基线一致）→ digest_dispatch PASS
MUTATION RESULT: PASS
```

## 本轮踩到的陷阱（已记为 D-474）

第一次变异用 `ctest -R '^digest_auto_selection_liveness$'` 查询——**ctest 名字
是 `digest_dispatch`，用例名不是 ctest 条目**。ctest 对"没有匹配的测试"返回
**rc=0**（只打印 `No tests were found!!!`），于是变异"存活"的假象出现。
修正：以正确的 ctest 条目为准，并把 `No tests were found` 显式判为错误。

## 验证

- 注释改动落在 `src/` ⇒ 内核指纹变化（D-471）：重新生成 perf-floor 报告
  `SUMMARY: PASS`（负控 3/3、性能 8/8），`assert-floor-headroom.py` PASS；
  **11 棵树**的 `perf_floor_headroom` 全部 100% 通过。
- `build-deliver` **124/124**；`digest_api.c` 恢复后 sha256 与基线一致。

## 未验证

- MSVC 腿（本机无 cl.exe）。
- s390x 侧的内核级变异（该树 KIMD 输出正确性已由 SP225 的强制 KAT 覆盖）。
