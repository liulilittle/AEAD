# SP327 — `aead_x509_check_host` 测试覆盖排查

## 背景

SP326 收尾候选：`aead_x509_check_host` 测试覆盖（RFC 6125 通配符边界）。

## 一、排查结论

- **测试覆盖**：`tests/api/test_x509.c:188-460` 已覆盖：
  - IPv4（`10.0.0.1`、前导零 `010.0.0.1` 拒绝，:188-191）；
  - IPv6（`2001:db8::1`、大小写不敏感，:215-228）；
  - 通配符（`*.example.com`，:95）；
  - SAN 缺失 / CN 回退（:417、:456-460）；
  - `aead_x509_hostname_matches` 便利函数（:250-268）。
- **OpenSSL 差异测试**：`test_x509_openssl_diff.c:158-162` 与
  `X509_check_host()`/`X509_check_ip_asc()` 对比。
- **结论**：**无缺陷**。

## 二、C0

构建零错误零警告；17 个门禁全部 PASS。

## 三、未验证

- 未验证通配符**多级**（`*.*.example.com`）的处理（RFC 6125 禁止）；
- 未验证 IDN（国际化域名）的 punycode 处理。
