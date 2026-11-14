import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-709 密钥材料路径 secure_zero 覆盖审查
[排查] SP381 未验证项——`aead_key.c` 与 clear 函数的 secure_zero 覆盖。
[结论] 无缺陷——`key_fail`/`key_init_ex` 清零；35 个 clear 函数含
      secure_zero；`aead_key_decrypt_block` 不存在（只需 encrypt 方向）。
[判据] 密钥材料路径须清零；clear 函数须覆盖全部上下文类型。
[实测] 2/2 关键函数清零；35 个 clear 函数覆盖。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **Every key-material path in `aead_key.c` is zeroised (`key_fail` on "
      "error, `key_init_ex` before validation and for the H/L_* temporaries) "
      "and 35 clear/cleanup functions across src/ carry `aead_secure_zero`.** "
      "There is no `aead_key_decrypt_block` — every eager constant starts from "
      "E(K, 0^128), so only the encrypt direction is needed. When auditing "
      "zeroisation, list the functions that *do* hold key material and confirm "
      "each zeroes, rather than counting call sites (SP382, D-709).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

