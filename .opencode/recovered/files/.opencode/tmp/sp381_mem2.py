import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-708 aead_key_encrypt_block ops 调用与 secure_zero 覆盖审查
[排查] SP380 同族——ops 调用签名一致性 + secure_zero 覆盖。
[结论] 无缺陷——SM4 3 参数 / AES 4 参数与 typedef 一致；soft 回退签名一致；
      secure_zero 914 处调用覆盖 20+ 文件。
[判据] ops 调用参数个数与 typedef 须一致（编译期保证，但须核对）；
       密钥材料路径须有 secure_zero 覆盖。
[实测] 2/2 签名一致；914 处 secure_zero。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_key_encrypt_block` calls the ops slots with the exact typedef "
      "arity (SM4: out/in/rk = 3; AES: out/in/rk/rounds = 4) and the soft "
      "fallbacks match; `aead_secure_zero` appears 914 times across 20+ source "
      "files.** Ops-slot calls are compile-checked, but the arity check is "
      "worth recording because a silent signature drift (adding a parameter to "
      "the typedef without updating the call) is caught only by the compiler — "
      "and only if the call goes through the typed pointer (SP381, D-708).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

