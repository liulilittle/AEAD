# SP326 — 证书吊销与主机名匹配排查

## 背景

SP325 收尾候选：证书吊销检查（CRL/OCSP）与主机名匹配。

## 一、排查结论

- **CRL/OCSP**：**明确不在范围内**（`include/aead/aead_x509.h:30-34`，
  文档化的 scope limit）——API 暴露 hook point，但 verifier 对仅剩
  revocation 问题的链返回 `AEAD_X509_ERR_OK`；调用方需带外处理；
- **主机名匹配**：**已实现**（`aead_x509_check_host`，`aead_x509.h:311`），
  遵循 RFC 6125/9525：
  - iPAddress SAN 仅与 IP-literal host 比较；
  - dNSName SAN 大小写不敏感，单一最左通配符；
  - CN 仅在无 SAN 时回退。
  - `aead_x509_hostname_matches`（:317）为便利函数。
- **结论**：**无缺陷**（CRL/OCSP 为文档化范围外；主机名匹配已实现）。

## 二、C0

构建零错误零警告；17 个门禁全部 PASS。

## 三、未验证

- 未验证 `aead_x509_check_host` 的测试覆盖（RFC 6125 通配符边界）；
- 未验证 CRL Distribution Point / OCSP EKU 的解析是否影响验证决策。
