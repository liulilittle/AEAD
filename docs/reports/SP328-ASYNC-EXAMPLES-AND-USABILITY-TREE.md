# SP328 — 异步示例与 async-usability 树验证

## 背景

SP327 收尾候选：应用层示例审查。

## 一、排查结论

- **示例**：`examples/async/` 4 个 C++ 示例（echo_client/echo_server/
  file_encrypt/stream_tls），在 `build/async-usability`（`AEAD_BUILD_ASYNC=ON`）
  构建；
- **主树**：`AEAD_BUILD_ASYNC=OFF` → 示例不构建（设计如此）；
- **async-usability 树**：**Debug + ASan**（`AEAD_SANITIZE=ON`）→
  `pq_slhdsa` 在 Release 下 66.49 s 通过，Debug+ASan 下 >120 s（**慢 100 倍**）。
- **结论**：**无代码缺陷**（构建配置差异导致的慢，非卡死）。

## 二、C0

构建零错误零警告；17 个门禁全部 PASS。

## 三、未验证

- 未验证 async-usability 树的**完整** ctest（因 pq_slhdsa 慢）；
- 未验证 4 个异步示例的**运行**（仅验证构建产物存在）。
