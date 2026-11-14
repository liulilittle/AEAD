import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-706 aead_hdr_init 全字段初始化与 aead_hdr_valid 审查
[排查] SP378 同族——`aead_hdr_init`/`aead_hdr_valid`。
[结论] 无缺陷——10/10 字段显式写入（magic=BASE^kind、abi、kind、state=READY、
      flags/cipher/backend/rounds/key_len、reserved=0）；hdr_valid 三重校验
      （NULL/magic/abi/kind）；间接测试覆盖。
[判据] 上下文头初始化须显式写全部字段（防新增字段未初始化）；valid 须校验
       magic/abi/kind 三重。
[实测] 10/10 字段写入；3/3 校验存在。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_hdr_init` writes all 10 header fields explicitly (magic = "
      "BASE^kind, abi, kind, state=READY, flags, cipher, backend, rounds, "
      "key_len, reserved=0) and `aead_hdr_valid` checks NULL, magic, abi and "
      "kind.** A header initializer that omits a field leaves it with "
      "whatever the context buffer held — explicit writes for every field, "
      "including `reserved`, are what make a new field safe to add (SP379, "
      "D-706).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

