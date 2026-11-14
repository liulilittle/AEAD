# SP316 — TLS/AEAD tag 比较路径排查（无缺陷）

## 背景

SP315 收尾候选：TLS 路径 tag 比较验证。

## 一、排查结论

`aead_tag_equal` 被 **9 个 AEAD 模式**用于 tag 验证（非 TLS 专用）：
`aead_aegis`、`aead_ascon`、`aead_ccm`、`aead_ccp`、`aead_eax`、
`aead_gcm`、`aead_gcm_siv`、`aead_ocb`、`aead_siv`。

→ 所有模式共用 `aead_tag_equal` 的极性契约；SP315 的极性反转变异
（`return 1 - aead_ct_memcmp(...)`）已被 AEAD open() 测试拦截（rc=8）。
**无缺陷**。

## 二、C0

构建零错误零警告；124/124 ctest 全过；17 个门禁全部 PASS。

## 三、未验证

- 未验证 TLS 层是否有**独立的** tag 比较（不经 `aead_tag_equal`）；
- 未验证各模式的 tag 长度是否都非零（空 tag 可能绕过比较）。
