import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-735 aead_key_init_ex 与 aead_key_init 差异及 backend 校验审查
[排查] SP407 候选——两个 init 的差异与 backend 校验。
[结论] 无缺陷——`_ex` 先清零再校验 NULL/cipher 域/key_len/backend_resolve；
      `init` 委托 `_ex(AUTO)`。
[判据] 失败路径须留全零上下文；cipher 域须排除无 schedule 的 ChaCha20。
[实测] 校验链完整。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_key_init_ex` zeroises the context *before* validating, so "
      "every failure path leaves a fully zeroed context; it rejects "
      "`cipher >= COUNT`, `NONE`, and `CHACHA20` (no schedule) with "
      "`AEAD_ERR_INVALID_ARG`, then key_len and backend.** Validate after "
      "zeroing, not before — that is what guarantees the failure-path "
      "invariant cheaply (SP408, D-735).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

