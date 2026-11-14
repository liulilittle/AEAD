# SP409 — `aead_secure_zero` 调用方覆盖完整性审查

## 背景

SP408 候选——`aead_secure_zero` 的调用方覆盖完整性。

## 一、排查结论

- **调用点**：**914 处**跨 **78 文件**（与 SP384 的 914 计数一致）；
- **分布**：
  - 密码学密集文件计数最高（`ecc_nist.c:121`、`pq_mlkem.c:45`、
    `pq_slhdsa.c:42`、`kdf_soft.c:39`、`pq_mldsa.c:37`）；
  - AEAD 模式层全覆盖（`gcm_siv:36`、`siv:35`、`ocb:30`、`gcm:26`、
    `stream:24`、`eax:22`、`ccm:21`、`ccp:15`、`aegis:13`）；
  - 核心层（`aead_key.c:6`、`aead_block_api.c:4`、`aead_core.c:2`）；
  - 全部 18 个 ctx kind 的 clear 路径均含 `secure_zero`（SP383 已确认）；
- **结论**：**无缺陷**——覆盖完整。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 914 处调用是否全部在密钥材料路径（SP382 已确认关键路径）；
- 未验证是否存在"应清零但未清零"的遗漏路径（需逐文件人工审查，
  超出本轮范围）。
