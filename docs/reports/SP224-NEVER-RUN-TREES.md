# SP224 — 清空 NEVER-RUN 构建树

## 动机

SP222 以「磁盘构建树 × 是否存在 `Testing/Temporary/LastTest.log`」清点全部 26 棵树，
发现 **10 棵 NEVER-RUN**。SP222 执行了其中 4 棵（arm32、riscv64、ppc64le、mips64、
loongarch64、aarch64、s390x 等主树），SP223 执行了 3 棵能力变体树，SP224 处理剩余 6 棵。

## 本轮动作

对每棵剩余树：读 `CMakeCache.txt` 确认真实身份 → `cmake --build` → 执行套件。

| 树 | 配置差异 | 结果 |
|---|---|---|
| `build-ssl3-aarch64` | `-march=armv8-a+crypto`，72 项注册 | **102/102 PASS** |
| `build-rv-sha` | riscv64 工具链，84 项注册，**0 个 .o**（从未构建） | 全量构建 0/0 → **98/98 PASS** |
| `build-sha-ppc64le` | `-mcpu=power8 -maltivec -mvsx`（主树用 power9） | 构建 0/0 → **98/98 PASS** |
| `build-sha-s390x` | s390x 工具链（主树为默认 CPU 模型） | 构建 0/0 → **98/98 PASS** |
| `build-tls10` | 仅 `AEAD_STRICT_WARNINGS=ON` 的原生树 | **121/121 PASS**（1 项合法跳过） |
| `build-mut` | 原生树，82 项注册 | **121/121 PASS**（1 项合法跳过） |

证据：`build/sp224-*.log`、`.opencode/tmp/sp224_probe.sh`、`.opencode/tmp/sp224_run1.sh`、
`.opencode/tmp/sp224_run2.sh`、`.opencode/tmp/sp224_run3.sh`、`.opencode/tmp/sp224_tls10.sh`。

## 派发证据（变体树与主树结论一致）

```
sha-ppc64le    gate: ppc-sha requested for SHA-256 -> ppc-sha (isa_present=1 auto=0)
deliver-ppc64le gate: ppc-sha requested for SHA-256 -> ppc-sha (isa_present=1 auto=0)
sha-s390x      gate: s390x-kimd-sha512 requested for SHA-512 -> s390x-kimd (isa_present=1 auto=1)
deliver-s390x  gate: s390x-kimd-sha512 requested for SHA-512 -> s390x-kimd (isa_present=1 auto=1)
sha-s390x      gate: s390x-kimd requested for SHA-256 -> soft (isa_present=0 auto=1)
```

`auto=0` 是 ppc-sha 的契约（单流入口做 4 倍冗余工作）；s390x 的 SHA-256 KIMD 位在
qemu 默认模型上不宣告，回退 soft 是正确行为。

## 关键结论

1. **NEVER-RUN 归零**：清点脚本输出 `grep -c NEVER-RUN` = **0**，共 32 行
   （`.opencode/tmp/sp222_enum.sh`）。
2. **原生树不能走交叉套件门禁**：`build-tls10` 无
   `CMAKE_CROSSCOMPILING_EMULATOR`，`qemu-cross-suite.sh` 按设计拒绝并 exit 3
   （fail-closed）。该拒绝是门禁正确性的证据，不是失败；原生树直接 `ctest`。
3. 三棵架构特定 SHA 变体树的结论与对应主树一致，**没有新发现**——新增价值是
   「首次执行」这一覆盖事实本身。

## 未验证

- `build-ssl3-debug` / `build-ssl3-san`（Debug 树，LastTest 存在）未纳入本轮。
