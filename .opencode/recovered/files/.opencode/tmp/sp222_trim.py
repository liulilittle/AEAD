import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8').read()
start = s.index('## D-400 ')
end = s.index('## D-401 ')
new = '''## D-400 【已压缩】测量框架的缺陷比被测代码的缺陷更常见，且每个只对一种密码显形
[症状] bench 里 ChaCha20-Poly1305 两行 `UNVERIFIED`、`ratio_soft≈1.0`（portable 实测慢 7x）。
[根因①] whole-call 变体在计时区内已 `Final+GET_TAG`，参考段又跑一次 teardown ⇒ **第二次
    Final**。AES-GCM/CCM 的第二次 GET_TAG 返回缓存 tag 看不出来；ChaCha20-Poly1305 在空消息上
    成功并把参考 tag 覆盖成空消息 tag ⇒ 行尾永远 UNVERIFIED，而产品字节完全正确。
[根因②] `raw_key` 模式无 key 上下文，`ccp_resolve()` 每次 seal 重新 resolve AUTO ⇒ 软腿与
    加速腿走**同一条路**；`bench_ciphers.c` 早有 `cipher_setup_soft`，修法没传播到 modes。
[判据] ① 变体若自己完成了 teardown 代表的工作，必须配独立 teardown；② 软/加速两腿相似度
    >0.9 时先怀疑两者跑同一条路；③ 缺陷只对一种密码显形时逐条列语义，不可外推。
[同族] D-397/D-398、D-335。

'''
s = s[:start] + new + s[end:]
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('D-400 compressed')

