# SP455 — HMAC-SHA256 / HKDF-SHA256 封装层审查

## 背景

SP454 候选——检查软后端是否提供 HMAC-SHA256（FIPS 198-1）/HKDF-SHA256（RFC 5869）封装层。

## 一、排查结论

- 全库搜索 `aead_hmac_*` / `aead_hkdf_*` / `hmac` / `hkdf`（`src/`、`include/`）：**零命中**；
- `src/soft/` 目录：仅 `sha256_soft.c` 提供原始 SHA-256 压缩函数，无 HMAC/HKDF 封装；
- `src/soft/digest_api.c` 仅调用 `sha256_soft` 原语，无 HMAC/HKDF 层；
- **结论**：HMAC-SHA256/HKDF-SHA256 封装层**未实现（非缺陷）**——代码库目前仅承诺原始 SHA-256 压缩原语，未承诺高层 MAC/KDF。

## 二、C0

纯审查未改码；ctest rc=0。

## 三、未验证

- 无（未实现，无需验证）；若后续追加 HMAC/HKDF，须按 FIPS 198-1/RFC 5869 独立向量验证并同步 selftest。
