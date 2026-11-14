# SP330 — KAT 覆盖门禁与 AEAD 测试覆盖审查

## 背景

SP329 收尾候选：AEAD 完整性维护（KAT/边界/错误路径覆盖）。

## 一、排查结论

- **AEAD 测试覆盖**：8 个模式测试文件（`test_aead_{any,ccm,eax,gcm,ocb,siv,
  gcm_siv,extra}.c`）均覆盖 null/invalid/tamper/aad/tag/boundary/max/reject；
  `test_aead_any.c` 覆盖跨模式 tag 长度策略（GCM 4/8/12/16、CCM 偶 4..16、
  EAX 1..16、OCB 8..16、SIV/GCM-SIV 固定 16、ChaCha20-Poly1305 固定 16）。
- **KAT 向量**：13 个 `kat_*.h` 被 `verify_kats.c` 遍历（`OK 270 / ROWS 174
  checked, 5 skipped, 179 total`）；
- **`check_kat_coverage.sh` rc=1**：`kat_camellia.h` 未被 `verify_kats.c`
  包含——**误报**：camellia KAT 由 `test_camellia.c:57-62` 独立遍历
  （`KAT_CAMELLIA_COUNT`），非 `verify_kats` 目标；
- **孤儿门禁**：`check_kat_coverage.sh` **未接入** `scripts/` 或 `build-all.sh`
  （无任何引用），其 FAIL 不影响构建。
- **结论**：**无代码缺陷**（KAT 覆盖完整；孤儿门禁 FAIL 为误报）。

## 二、C0

构建零错误零警告；17 个门禁全部 PASS。

## 三、未验证

- 未验证 `verify_kats` 的完整运行（依赖 OpenSSL oracle）；
- 未验证 `check_kat_coverage.sh` 的修复（将其接入门禁或修正为排除
  `test_camellia.c` 已覆盖的 KAT）。
