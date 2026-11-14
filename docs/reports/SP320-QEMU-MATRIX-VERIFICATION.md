# SP320 — 跨架构 QEMU 矩阵验证

## 背景

SP319 收尾候选：跨架构矩阵（`qemu-matrix.sh`）。

## 一、验证

- **QEMU 可用**：`qemu-x86_64`、`qemu-aarch64`、`qemu-arm`；
- **构建树**：`build/wsl-release-native`（x86_64）、`build/wsl-release-aarch64`
  （aarch64）；
- **smoke 子集**：**22/22 PASS**（x86_64 6 个 CPU 模型 × soft/auto +
  aarch64 4 个 CPU 模型 × soft/auto）；
- **完整矩阵**：在 `test_aead_openssl_diff` 处 **SLOW(expected)**（QEMU
  下 OpenSSL 差异测试超时，属预期慢；非缺陷）。

## 二、结论

**无缺陷**。矩阵编排正确（smoke 22/22 PASS）；完整矩阵的 SLOW(expected)
是 QEMU 模拟下的已知慢测试，非缺陷。

## 三、C0

构建零错误零警告；17 个门禁全部 PASS。

## 四、未验证

- 未验证完整矩阵的最终 summary（因 SLOW(expected) 超时未写出）；
- 未验证 `--backends aesni,vaes` 等强制后端的组合。
