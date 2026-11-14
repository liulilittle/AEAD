# SP260 — 处置 10 个未使用公共宏：白名单 + 自检

## 背景

SP259 收尾候选：处置 10 个未使用公共宏（逐一判定"有意保留"或"误放公共头"）。

## 一、逐一审查：全部是有意的 API 面

对 10 个宏逐一查上下文（`sp260_ctx.py`）与**同 header 兄弟宏的使用率**
（`sp260_siblings2.py`）：

| 宏 | header | 兄弟宏使用率 | 判定 |
|---|---|---|---|
| `AEAD_AES_BCAST_BYTES` | aead_common.h | 20/25 | 有意（AVX-512 预广播步幅） |
| `AEAD_ARIA_KEY_PAD_BYTES` | aead_aria.h | 11/13 | 有意（结构体填充） |
| `AEAD_ARIA_MAX_KEY_SIZE` | aead_aria.h | 11/13 | 有意（`MIN` 的对应） |
| `AEAD_HKDF_MAX_OUT_BYTES` | aead_kdf.h | 15/18 | 有意（RFC 5869 L 上界） |
| `AEAD_HMAC_CTX_ALIGN` | aead_kdf.h | 15/18 | 有意（上下文契约的对齐半） |
| `AEAD_POLY1305_KEY_BYTES` | aead_common.h | 20/25 | 有意（RFC 8439） |
| `AEAD_POLY1305_TAG_BYTES` | aead_common.h | 20/25 | 有意（RFC 8439） |
| `AEAD_TLS13_SCHEDULE_ALIGN` | aead_kdf.h | 15/18 | 有意（对齐半） |
| `AEAD_TLS_HRR_RANDOM_BYTES` | aead_tls_ext.h | 43/44 | 有意（RFC 8446 HRR） |
| `AEAD_TLS_HS_MSG_HELLO_REQUEST` | aead_tls_handshake.h | 25/26 | 有意（补全消息类型集） |

**判定**：全部 10 个都坐在**活跃使用的 API 组**里（兄弟宏 80%-100% 被使用），
且都在 header 里有**有意义的注释**说明其用途。它们是**有意的公共 API 面**，
不是死重。**不删除**。

## 二、处置：白名单 + 理由 + 自检

`scripts/check-doc-macro-usage.py` 加：

1. **`WHITELIST`**：10 个宏各带**理由**（无理由的条目视为白名单自身的缺陷）；
2. **自检**：每个白名单条目必须**仍然存在**且**仍然未使用**——
   - 宏消失 → `FAIL whitelist: ... is not defined`；
   - 宏获得调用者 → `FAIL whitelist: ... is now USED; drop it`。

```
RESULT: PASS -- 10 unused macro(s), all whitelisted with a reason
```

**自检的价值**：白名单不是"永久豁免"，而是**带到期条件的豁免**——
一旦宏被使用（说明它确实有用）或消失（说明它被清理），白名单必须同步更新。

## 三、一个探针缺陷：脚本扫到自己

初版自检报"10 个白名单宏**全部已被使用**"——因为 `all_text()` 扫描 `scripts/`，
而**脚本自身的 WHITELIST 里写着这 10 个宏名**。
**修正**：`all_text()` 用 `os.path.abspath(__file__)` 排除脚本自身。
**教训**：自我引用的扫描器必须排除自己，否则"记录"会被当成"使用"。

## 四、另一处：报告措辞

初版在"有未白名单的宏"时仍打印 `all whitelisted with a reason`——**措辞与事实不符**。
修正：区分两种 PASS：
- 全部有理由 → `all whitelisted with a reason`；
- 有未记录的 → `N WITHOUT a recorded reason: ...`（仍是 PASS，但明确指出）。

## 五、自测与变异

自测（`.opencode/tmp/sp260_selftest.py`）：
真树 rc=0；未白名单的未使用宏被报告且标 `(no reason recorded)`；
白名单条目指向**不存在的宏** → rc=1；白名单条目指向**已获得调用者的宏** → rc=1。

| 变异 | 结果 |
|---|---|
| A：禁用白名单自检 | **KILLED**（`a whitelist entry for a missing macro must fail`） |
| B：移除脚本自身排除 | **KILLED**（真树自检失败） |
| 还原后 | selftest rc=0 |

## 六、C0

本轮无 C 代码改动（仅修改一个 Python 工具），编译门不适用；
五个文档门禁全部 rc=0。

## 未验证

- 白名单的**理由**是基于注释与兄弟宏使用率的人工判断，未逐一确认
  "调用方明天真的会用"；若将来确认某个宏确实无用，应删除而非继续白名单。
- "未使用"仍基于静态文本搜索（X-macro 间接使用会误报）。
