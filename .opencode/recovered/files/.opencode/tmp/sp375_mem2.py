import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-702 aead_key_sane / 访问器与 aead_key_encrypt_block 边界审查
[排查] SP374 同族——`aead_key_sane`/访问器/`aead_key_encrypt_block`。
[结论] 无缺陷——三重 sane 检查；访问器安全默认（NONE/AUTO/0）；clear
      NULL 安全 + 清零；encrypt_block SM4/AES 双路径 NULL 检查 + soft
      回退 + note_use；测试覆盖 `test_core_utils.c:404-532`。
[判据] key 上下文访问器须对非法上下文返回安全默认；内核槽位 NULL 须回退
       soft 并记账；失败须清零。
[实测] 3/3 访问器安全默认；2/2 路径 NULL 检查；fail 清零。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_key_sane` is a triple check (NULL, hdr_sane, kind == KEY) and "
    "every key accessor returns a safe default on failure: cipher -> NONE, "
    "backend -> AUTO, rounds -> 0.** `aead_key_encrypt_block` checks both the "
    "SM4 and AES ops slots for NULL and falls back to the soft kernel with a "
    "SOFT note_use. A key accessor that reads a header field without the kind "
    "check reports garbage for a foreign pointer (SP375, D-702).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

