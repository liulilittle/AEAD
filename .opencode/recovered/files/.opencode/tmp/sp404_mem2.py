import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-731 aead_poison_check 调用方覆盖审查
[排查] SP403 候选——`aead_poison_check` 使用状态。
[结论] **死代码**——`src/` 0 处、`tests/` 0 处；`AEAD_INLINE` internal。
      同族 SP345 `aead_ct_eq_u8`。**待决（删除或保留）**。
[判据] internal inline helper 无调用方即死代码。
[实测] src 1 处（定义自身）、tests 0 处。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_poison_check` is dead code: `src/` has 0 call sites and "
      "`tests/` has 0 references; it is an `AEAD_INLINE` internal helper "
      "(same family as SP345 `aead_ct_eq_u8`).** When an internal inline "
      "helper has no caller, record it as dead code and defer the "
      "delete/keep decision to the user — do not silently remove an "
      "internal header symbol that a future caller may need (SP404, D-731).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

