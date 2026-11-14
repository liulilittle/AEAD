import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-688 身份 helper 枚举覆盖审查（cipher/mode/backend）
[排查] SP360 同族——三张 name switch 表与枚举的一致性。
[结论] 无缺陷——`aead_cipher_name` 6/6、`aead_mode_name` 16/16、
      `aead_backend_name` 13/13 完整覆盖（无遗漏/多余/重复 + default）；
      `block_size`/`key_size`/`key_len_ok` 域行为正确；测试覆盖全枚举 + 未知值 + 边界。
[判据] 身份枚举的 switch 表须完整覆盖，未知值须安全返回 "unknown"/0。
[实测] 6/6、16/16、13/13 覆盖；未知值 → "unknown"/0。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **All three identity switch tables are complete: `aead_cipher_name` 6/6, "
    "`aead_mode_name` 16/16, `aead_backend_name` 13/13, each with a `default` "
    "\"unknown\".** The domain helpers behave correctly: AES accepts 16/24/32 "
    "key lengths (the comment explains why), SM4/ChaCha20 accept only their "
    "own, and unknown ciphers return 0. Tests sweep every enum value, the "
    "unknown sentinel, and the AES cross-length acceptance (SP361, D-688).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

