import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-697 aead_backend_note_use 调用点覆盖审查
[排查] SP369 同族——验证 SCOPE 宣称的 Phase 5 原语插桩覆盖。
[结论] 无缺陷——78 处调用点；SCOPE 宣称的 6 类原语（block/ChaCha20/
      Poly1305/CMAC/GHASH/POLYVAL/XTS）全部插桩；加速路径记 latch、soft
      回退记 SOFT，与计数语义一致。
[判据] 插桩声明须与实际调用点一致；加速/回退路径须分别记对应 backend。
[实测] 78 处调用点；6/6 原语覆盖。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_backend_note_use` has 78 call sites covering every Phase 5 "
    "primitive named in its SCOPE comment (block, ChaCha20, Poly1305, "
    "CMAC/GHASH/POLYVAL, XTS), with accelerated paths recording the latched "
    "backend and soft fallbacks recording SOFT.** When a counter claims to "
    "prove which kernel ran, verify the claim by inventorying every call site "
    "and mapping it to the primitive it instruments — a SCOPE comment is a "
    "claim, not evidence (SP370, D-697).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

