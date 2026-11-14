import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-726 block_key_get 的 want_sm4 校验审查
[排查] SP397 未验证项——cipher/want_sm4 一致性。
[结论] 无缺陷——NULL/hdr_valid/cipher↔want_sm4 一致/AES rounds∈{10,12,14}/
      poison 拒绝；9/9 向量正确。
[判据] 布尔选择参数须与上下文 cipher 强制一致；rounds 须域校验。
[实测] 9/9 向量正确。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`block_key_get` rejects a cipher/want_sm4 mismatch with "
      "`AEAD_ERR_STATE` and validates AES rounds ∈ {10,12,14} with "
      "`AEAD_ERR_CTX_CORRUPT`; poison backends fail the dispatch path with "
      "`AEAD_ERR_INTERNAL`.** A boolean selector must be checked against the "
      "context's actual cipher, not trusted — model both directions of the "
      "mismatch (SM4 key+AES request, AES key+SM4 request) and the rounds "
      "domain (SP399, D-726).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

