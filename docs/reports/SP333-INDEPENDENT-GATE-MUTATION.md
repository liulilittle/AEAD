# SP333 — 独立门禁变异敏感性验证

## 背景

SP332 确认 7 个独立门禁全部 rc=0。本轮验证它们是否**真能检测回归**
（变异敏感性）。

## 一、变异测试结果

| 门禁 | 变异 | 结果 |
|------|------|------|
| `check-text-encoding.py` | 注入 U+FFFD 到 `aead_internal.h` | **KILLED**（rc=1→0） |
| `check-floor-model.py` | 改 model 的 `floor_tsc_cpb()` | **KILLED**（rc=1→0） |
| `digest-ship-check.sh` | 改 `digest_api.c` 函数名 | **KILLED**（rc=1→0） |
| `check-missing.sh` | — | 非门禁（审计辅助，输出 count） |
| `tls1011-interop.sh` | — | 未变异（依赖外部 OpenSSL） |
| `tls12-psk-interop.sh` | — | 未变异（依赖外部 OpenSSL） |
| `isa-kernel-census.py` | — | 非门禁（报告脚本） |

## 二、结论

- **3/3 可变异门禁全部 KILLED**——独立门禁**真能检测回归**；
- `check-missing.sh`/`isa-kernel-census.py` 非门禁（审计/报告），不应接入
  门禁集；
- TLS interop 门禁未变异（依赖外部 OpenSSL，变异风险高）。

## 三、C0

构建零错误零警告；ctest rc=0（变异恢复后）。

## 四、未验证

- 未验证 TLS interop 门禁的变异敏感性；
- 未将独立门禁接入门禁集（须用户定方案）。
