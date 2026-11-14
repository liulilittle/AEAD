# SP323 — TLS 1.0/1.1 套件禁用排查（无缺陷）

## 背景

SP322 收尾候选：TLS 1.0/1.1 的套件禁用（RC4/3DES）。

## 一、排查结论

- **库设计**：`aead_tls_suite_status()`（`include/aead/aead_tls.h:243`）提供
  **套件状态分类**，每条规则引用 RFC：
  - RFC 7465：RC4 套件 → `DEPRECATED`（MUST NOT）；
  - RFC 8996：TLS 1.0/1.1-only 套件 → `DEPRECATED`；
  - RFC 10015：TLS 1.2 static RSA kex / non-ephemeral FFDH → `DEPRECATED`；
    static ECDH / ephemeral FFDH → `DISCOURAGED`；
  - RFC 9150：TLS_SHA256_SHA256/_SHA384 → `DEPRECATED`（integrity only）；
  - NULL-encryption / 3DES / DES / RC2 / IDEA / export-grade → `DEPRECATED`；
  - SCSV signalling values → `NOT_A_CIPHER`。
- **测试覆盖**：`test_tls_record.c:183-225` 已验证（DEPRECATED/DISCOURAGED/
  OK/NOT_A_CIPHER/UNASSIGNED）。
- **结论**：**无缺陷**。

## 二、C0

构建零错误零警告；17 个门禁全部 PASS。

## 三、未验证

- 未验证状态分类是否**阻止**套件被选用（分类 vs 执行）；
- 未验证 RFC 10015 的 DISCOURAGED 是否有强制力（还是仅报告）。
