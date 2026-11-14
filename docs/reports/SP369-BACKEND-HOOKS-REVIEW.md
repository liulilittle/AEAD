# SP369 — 测试钩子审查（use_counts / force_poison / note_use）

## 背景

SP368 同族——审查 `src/core/aead_backend_hooks.c` 的计数器表、poison 钩子
与 `note_use` 索引钳制。

## 一、排查结论

- **计数器表**：`g_use_counts[AEAD_BACKEND_COUNT]`（13 项），库自有、
  只读暴露（`aead_backend_use_counts` 无条件返回）；
- **`note_use` 索引钳制**（`:40-63`）：`id >= AEAD_BACKEND_COUNT` →
  `id = AEAD_BACKEND_AUTO`（索引 0 吸收 poison 调用），**无 OOB**；
- **poison id**：`0xFF`（255）在表外（≥ 13），不会被真实 latch；
- **`force_poison`**（`:75-83`）：`AEAD_ENABLE_TEST_HOOKS` 下武装并
  `AEAD_OK`；否则 `AEAD_ERR_NOT_SUPPORTED`（shipped 构建无法被意外切换）；
- **原子递增**：`__atomic_add_fetch` + `__ATOMIC_RELAXED`（计数器只读、
  单调递增，RELAXED 足够）；单线程构建退化为普通 `++`；
- **poison_armed/disarm 配对**：`aead_backend_poison_armed`/`disarm`
  成对存在；
- **测试覆盖**：`tests/api/test_api_core.c:167-285`（计数覆盖 + 计数跟随
  执行内核而非 latch）、`test_aead_ccm.c:751`、`test_aead_gcm_siv.c:706`；
- **结论**：**无缺陷**。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 未验证 `note_use` 的递增是否覆盖全部 Phase 5 原语（SCOPE 注释说明
  仅 block/ChaCha20/Poly1305/CMAC/GHASH/POLYVAL/XTS）；
- 未验证 poison 钩子在端到端测试中的行为（需 `AEAD_ENABLE_TEST_HOOKS`
  构建）。
