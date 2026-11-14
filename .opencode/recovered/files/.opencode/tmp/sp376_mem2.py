import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-703 aead_key_init / aead_key_init_ex 参数校验与失败清零审查
[排查] SP375 同族——`aead_key_init_ex` 参数校验 + 失败卫生。
[结论] 无缺陷——6 项参数校验（NULL/cipher/key_len/backend）+ 先清零后校验；
      7 返回点全部安全；临时缓冲区清零；init 委托 AUTO；测试覆盖
      `test_modes.c:104-205`。
[判据] 密钥初始化失败须留下全零上下文；参数校验须覆盖 NULL/枚举/长度；
       临时密钥材料须清零。
[实测] 6/6 校验存在；7/7 返回安全；临时缓冲区清零。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_key_init_ex` validates six things (key_ctx, key, cipher domain, "
    "ChaCha20-exclusion, key_len, backend resolve) and zeroes the context "
    "before validating, so every failure path leaves it zeroed.** Key "
    "initialisation is where a partial schedule left in memory is a key "
    "material leak — zero first, validate second, and clear the H/L_*/L_$ "
    "temporaries at the end (SP376, D-703).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

