# SP228 — s390x KIMD-SHA512 内核的执行与正确性取证

## 动机

SP225 与 SP226 的报告都把"**s390x 侧未做内核级变异**"列为未验证项。本轮关闭它：
对 `src/sp4/s390x_cpacf.c` 的 KIMD-SHA512 路径做两种变异，验证
`digest_kat_s390x-kimd-sha512`（强制该 tier 跑全套 KAT）既证明**内核真的执行**，
也证明**输出正确性真的被检查**。

## 变异 A：喂给 CPACF 错误的块长（证明内核被执行）

```c
 s390x_kimd((unsigned long)S390X_FC_KIMD_SHA_512, state, data,
-           nblocks * 128u);
+           nblocks * 64u);
```

| 层级 | 基线 | 变异 |
|---|---|---|
| 二进制（qemu-s390x -cpu max） | rc=0 | **rc=132**（`uncaught target signal 4 (Illegal instruction)`） |
| ctest | rc=0 PASS | **rc=8 FAIL** |

崩溃点在 `digest_sha2_fips180`。**能 trap 本身就证明 KIMD 内核被真正调用**——
若该内核未被执行（像 SP225 的 ppc-sha 那样），这个变异会毫无效果。

## 变异 B：静默污染摘要（证明正确性被检查）

```c
 s390x_kimd((unsigned long)S390X_FC_KIMD_SHA_512, state, data,
            nblocks * 128u);
+state[0] ^= 1u;   /* MUTANT: silently corrupt the digest */
```

不 trap、不崩溃，只是输出错：

| 层级 | 基线 | 变异 |
|---|---|---|
| 二进制 | rc=0 | **rc=1**：`digest_sha2_fips180 (4 failed check(s))`、`digest_sha2_long_message (4)`、`digest_million_a (1)` |
| ctest | rc=0 PASS | **rc=8**：`89 - digest_kat_s390x-kimd-sha512 (Failed)` |

失败用例正是覆盖多块 SHA-512 的三个（FIPS 向量、长报文、百万 a），
与变异位置（`aead_s390x_sha512_blocks`）精确对应。

## 恢复与回归

- 两次变异均逐字节还原：`sha256sum src/sp4/s390x_cpacf.c` = `fe1a924d567f4159…`
  （与变异前基线一致）。
- 还原后重建 0 error；`build-sha-s390x` 的 `ctest -R digest` **26/26 PASS**。

## 结论

s390x KIMD-SHA512 内核现在同时具备：

1. **执行证据**（变异 A 触发 SIGILL，SP223 的 riscv 同类证据在 s390x 侧成立）；
2. **正确性证据**（变异 B 被强制 KAT 精确点名）。

SP225/SP226 报告的"s390x 内核级变异未验证"条目就此关闭。

## 未验证

- s390x 的 KIMD-SHA-256 功能码（fc=2）：qemu `-cpu max` 不宣告该位，本机无可观测
  场景，仍只能由代码审查与 SHA-512 侧类比覆盖。
- 真机 s390x 硬件上的行为（本机只有模拟器）。
