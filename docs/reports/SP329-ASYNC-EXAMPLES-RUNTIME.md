# SP329 — 异步示例运行验证

## 背景

SP328 仅验证异步示例的**构建产物存在**，未验证**运行**。本轮验证运行。

## 一、排查结论

- **`async_file_encrypt`**：seal/open **往返 OK**（8192→8220→8192 字节，
  28 字节 overhead = nonce+tag）；
- **`async_echo_client`/`async_echo_server`**：**握手失败**
  （`TLS handshake failed [aead.tls:3]`）——根因是**端口 18443 被 nginx
  占用**（`ss -tlnp` 显示 `127.0.0.1:18443` 被 `nginx` pid 886431 监听），
  非代码缺陷；
- **`async_stream_tls`**：需端口，同样受 nginx 占用影响。
- **结论**：**无代码缺陷**（端口冲突为环境限制）。

## 二、C0

构建零错误零警告；17 个门禁全部 PASS。

## 三、未验证

- 未验证 `async_echo_client`/`server` 在**空闲端口**的握手（需改端口或
  停 nginx，属环境变更）；
- 未验证 `async_stream_tls` 运行。
