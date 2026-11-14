


















































## Events and state

```c
typedef enum aead_tls_hs_event {
    AEAD_TLS_HS_WANT_READ = 0,   /* need more bytes from the peer          */
    AEAD_TLS_HS_WANT_WRITE,      /* out[] holds a complete message to send */
    AEAD_TLS_HS_DONE,            /* handshake complete; use the record layer */
    AEAD_TLS_HS_ERROR            /* protocol violation                     */
} aead_tls_hs_event;

typedef enum aead_tls_hs_state { /* coarse phase, see the header for values */
    AEAD_TLS_HS_STATE_INIT = 0,
    AEAD_TLS_HS_STATE_CLIENT_HELLO,
    AEAD_TLS_HS_STATE_SERVER_HELLO,
    AEAD_TLS_HS_STATE_SERVER_FLIGHT,
    AEAD_TLS_HS_STATE_CLIENT_FLIGHT,
    AEAD_TLS_HS_STATE_HANDSHAKE_DONE,
    AEAD_TLS_HS_STATE_CONNECTED,
    AEAD_TLS_HS_STATE_CLOSED,
    AEAD_TLS_HS_STATE_FAILED
} aead_tls_hs_state;

#define AEAD_TLS_HS_MILESTONE_EARLY        0x01u
#define AEAD_TLS_HS_MILESTONE_HANDSHAKE    0x02u
#define AEAD_TLS_HS_MILESTONE_APPLICATION  0x04u
#define AEAD_TLS_HS_MILESTONE_COMPLETE     0x08u
```

