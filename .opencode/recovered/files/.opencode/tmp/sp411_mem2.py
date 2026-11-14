import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-738 aead_key_dbl 调用方覆盖与重复实现审查
[排查] SP410 候选——`aead_key_dbl` 调用方与实现。
[结论] **缺陷**——2 处调用；与 `aead_dbl_128` 语义等价（8/8 向量）但
      **重复实现**（违反 C7-C9，`aead_api_internal.h:60-67` 明确禁止复制）。
[判据] 同一操作须单一实现；复制会导致分歧。
[实测] 8/8 向量语义等价；`aead_key.c:28` 已含 api_internal.h。
[下一步] 待决：统一为 `aead_dbl_128` 或保留（须用户定方案）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_key_dbl` duplicates `aead_dbl_128` (GF(2^128) doubling, "
      "semantically equivalent in an 8-vector model) even though "
      "`aead_key.c` already includes `aead_api_internal.h` and that header "
      "explicitly warns against copying the helper.** When two helpers "
      "implement the same mathematical operation, unify them — a byte-loop "
      "copy and a 64-bit copy will drift on byte order, in-place safety, or "
      "reduction constant (SP411, D-738).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

