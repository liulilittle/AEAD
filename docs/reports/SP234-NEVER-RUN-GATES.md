# SP234 — 脚本执行覆盖清点 + 两个变异门禁首次跑通并修好

## 一、清点：`scripts/` 下 79 个脚本的执行证据

按 `build/` 下文件名与顶层 `*.log/*.txt/*.md` 内容匹配，分三类：

| 类别 | 数量 |
|---|---|
| EVIDENCED | 64 |
| NEVER-RUN（无任何证据） | **15** |
| SELFTEST-ONLY | 0 |

15 个里再按"是否被别的脚本/CMake 引用"分类：

- **辅助脚本（已被间接执行，不算缺口）**：`ed25519/make_leaky.py`、
  `ed25519/mk_cli_fixture.py`、`floor-model/*.py`、`gen-vectors.sh`、
  `oracle-diff.sh`、`gen_des_sbox_variants.py`、`gen_ed25519_base_table.py`、
  `gen_ed25519_vectors.py`、`check-cxx-overhead.sh`（由 `tests/cxx/CMakeLists.txt`
  注释说明为手动运行）。
- **真正的独立验证门禁（0 引用、从未跑过）**：`aead-mutation.sh`、
  `digest-mutation.sh`（前者调用后者）、`cross-arch-identity.sh`、
  `build-perf-usability.sh`、`test-async-usability.sh`。

## 二、`/tmp` 违规第二轮：裸 `mktemp`（SP232 扫描口径不完整）

SP232 只匹配了 `"${TMPDIR:-/tmp}/..."` 形态，漏掉**裸 `mktemp`**（默认走
`$TMPDIR` 或 `/tmp`）。复扫发现 8 处真实违规，全部改到 `$ROOT/.opencode/tmp`
（缺 `ROOT` 的补上，`aead-mutation.sh`/`digest-mutation.sh` 用 `cd` 后 `ROOT=$(pwd)`，
`tls12-resume-interop.sh` 由 `HERE` 推出 `ROOT`）：

`aead-mutation.sh`、`digest-mutation.sh`、`gen-vectors.sh`、`oracle-diff.sh`、
`qemu-matrix.sh`、`qemu-smoke.sh`、`ssl3-interop.sh`、`tls12-resume-interop.sh`。

`bash -n` 8/8 通过；复扫只剩 `perf-floor-gate.sh:646`，那处 `mktemp "$dir/.restore.XXXXXX"`
的 `$dir` 是源文件所在目录（仓库内），**不是违规**。

## 三、两个变异门禁首次运行即暴露缺陷

### 3.1 `digest-mutation.sh`：MD5 变异锚点失效（D-484）

现象：`MUTATION-SETUP-FAILED md5-s3`、`mutation anchor not unique (0)`。
根因：锚点 `'    6u, 10u, 15u, 21u,  6u, 10u, 15u, 21u,'` 指向 MD5 的**旋转常量表**，
而 `src/soft/md5_soft.c` 早已重构成**完全展开的 `AEAD_MD5_S(F, a,b,c,d, k, s, rot)` 调用**
（旋转量作为最后一个参数内联）——锚点字符串在源码里出现 0 次。
修法：把锚点换成唯一的一行（k=63 的 F4 末轮），变异其旋转量 `21u → 22u`，
与原来的"改旋转表项"语义一致。
结果：**PASS（5 mutations red, 5 restores green）**。

### 3.2 `aead-mutation.sh`：`gcm-fragment-fold` 红证缺失（D-485）

现象：`MUTATION gcm-fragment-fold: NOT DETECTED (test still green)`。
诊断：该变异与 **#1 `gcm-decrypt-fold` 的改动代码完全相同**（同一文件、同一锚点、
同一 XOR），只是目标测试不同——#1 打 `aead_backend_parity`（**RED**），
#6 打 `aead_fragment_consistency`（**绿**）。所以问题在测试。

根因链：
1. `src/aead/aead_gcm.c:626` 有**两级阈值**：消息带尾（`tail != 0`）时，
   fused 前缀必须 ≥ **3584** 字节才走 fused 内核，否则 `fused_len = 0` 整个跳过。
2. 流式路径总是留尾（最后一块要留给 tag），所以 `aead_fragment_consistency`
   的 `g_lens` 最长 **1024** → 前缀永远 < 3584 → **fused 内核从未被执行**。
3. 对照：`test_aead_backend_parity.c:76` 的长度集含 **4096/4097/16384/16385**，
   所以它能抓到。

修法：`tests/aead/test_aead_fragment_consistency.c` 把 `g_lens` 扩到
`3584/4096/8192`，并把 `FRAG_MAX` 从 1024 提到 8192（否则缓冲区溢出，
**所有模式**都会报 `one-shot seal failed`——那是测试自身的容量缺陷，不是库缺陷）。

验证（`build/wsl-release-native`）：

| 阶段 | 结果 |
|---|---|
| 扩长度 + 提 FRAG_MAX，无变异 | **EXIT=0**（干净） |
| 施加 `gcm-fragment-fold` 变异 | **EXIT=1**，精确报 `AES-GCM: one-shot open failed at n=3584/4096/8192` |
| 还原变异 | **EXIT=0** |

结果：`aead-mutation.sh` **PASS（7 mutations red, 7 restores green）**。

## 四、副作用复核

- `build-deliver` **124/124**（含改动后的 `aead_fragment_consistency`）。
- `tests/` 不在 `KERNEL_FP_SCOPE="src include"` 内，性能地板指纹不受影响。
- 未跑：`cross-arch-identity.sh`、`build-perf-usability.sh`、
  `test-async-usability.sh`（本轮聚焦两个变异门禁；这三个留作下一轮）。

## 未验证

- `cross-arch-identity.sh` / `build-perf-usability.sh` / `test-async-usability.sh`
  仍未运行（清点已确认它们从未执行）。
- 变异门禁只在 `build/wsl-release-native`（gcc）上跑通，未在 clang 树验证。
