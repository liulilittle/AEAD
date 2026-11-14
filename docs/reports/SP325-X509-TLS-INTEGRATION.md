# SP325 — X.509 与 TLS 集成验证

## 背景

SP324 收尾候选：X.509 与 TLS 集成验证。

## 一、验证

- **X.509 测试**：`ctest -R x509` → **4/4 PASS**（`api_x509`、
  `api_x509_ed25519`、`api_x509_ed25519_openssl_diff`、
  `api_x509_openssl_diff`）；
- **TLS 集成入口**：`aead_x509_verify_chain`（`src/modes/aead_x509.c:2223`）
  是 TLS 证书路径验证入口，含 `purpose_server` 检查（:2283-2293）与
  `AEAD_X509_ERR_INVALID_PURPOSE`（:2151）；
- **OpenSSL 差异测试**：`test_x509_openssl_diff.c` 验证 SSL-server purpose
  与 `aead_x509_verify_chain()` 匹配。
- **结论**：**无缺陷**。

## 二、C0

构建零错误零警告；17 个门禁全部 PASS。

## 三、未验证

- 未验证证书链**吊销**检查（CRL/OCSP）；
- 未验证主机名（SAN/CN）匹配。
