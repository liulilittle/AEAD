












































## 事件与状态

```c
typedef enum aead_tls_hs_event {
    AEAD_TLS_HS_WANT_READ = 0,   /* 需从对端读更多字节                    */
    AEAD_TLS_HS_WANT_WRITE,      /* out[] 持有完整待发消息                */
    AEAD_TLS_HS_DONE,            /* 握手完成,进入记录层                   */
    AEAD_TLS_HS_ERROR            /* 协议违规                              */
} aead_tls_hs_event;
```

状态取值(`AEAD_TLS_HS_STATE_*`)见头文件;里程碑
`AEAD_TLS_HS_MILESTONE_EARLY/HANDSHAKE/APPLICATION/COMPLETE` 表示密钥可用的时刻。

---

## 上下文

```c
#define AEAD_TLS_HANDSHAKE_CTX_BYTES 1408u
#define AEAD_TLS_HANDSHAKE_CTX_ALIGN 64u

