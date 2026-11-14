import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8').read()
start = s.index('## D-405 ')
end = s.index('## D-406a')
new = '''## D-405 【已压缩】"厂商有这个名字"≠"厂商能把它算对"；差分前必须实测映射与能力边界
[实测] OpenSSL 3.0.13 `EVP_CIPHER_fetch()`：成功 = GCM/CCM/OCB/SIV（keysize 双倍、
    ivlen=0）/XTS/CBC/ARIA-GCM/ChaCha20-Poly1305；失败（unsupported）= EAX/SM4-GCM/
    SM4-CCM/CAMELLIA-GCM ⇒ 能做随机差分的 AEAD 只有 GCM/CCM/CCP/OCB/SIV。
[映射必须探针验证] SIV 的 nonce 要作为**最后一个 AD 分量**传入（RFC 5297 S2V 顺序）；
    OCB 的 `SET_TAG` 必须在 key/IV 初始化**之前**，且 `SET_IVLEN(16)` 被 provider 拒绝。
[厂商缺陷] AES-SIV 无法处理空明文：`EVP_EncryptFinal_ex` 返回 0 且不排任何错误；
    1 字节则正常 ⇒ 空明文必须从差分排除，并在注释写明测量依据，禁止静默 `continue`。
[判据] ① 差分前写探针确认"两边算的是同一件事"（参数映射、顺序、边界拒绝）；
    ② 不可比的模式逐个实测给障碍；③ provider 拒绝我们文档允许的参数是**发现**不是可跳过；
    ④ 失败断言数≠用例数时先查宏语义（`aead_test_check_mem` 在 `len==0` 直接返回）。
[同族] D-404、D-401、D-400。

'''
s = s[:start] + new + s[end:]
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('D-405 compressed')

