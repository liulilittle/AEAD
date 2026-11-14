import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-705 expand_key_auto 回退逻辑与契约审查
[排查] SP377 同族——`aead_key_expand.c` AES/SM4 分派与回退。
[结论] 无缺陷——AES 5 后端 switch + GFNI 门控 + portable 回退；SM4 ZKSED
      门控 + portable 回退；SM4 字节一致契约（差分测试固定）；加速
      schedule 定义存在（aes_keygen_gfni.c:65、riscv64_zkn.c:519）。
[判据] 密钥编排分派须覆盖全部加速后端且门控正确；无加速 schedule 须回退
       portable；加速与 portable 须字节一致。
[实测] 5/5 后端覆盖；GFNI/ZKSED 门控正确；回退存在。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_aes_expand_key_auto` switches over all five x86 backends but "
      "gates the GFNI schedule on `aead_backend_available(GFNI)`; "
      "`aead_sm4_expand_key_auto` gates the RISC-V ZKSED schedule on "
      "`AEAD_RV_ZKSED`; both fall back to the portable schedule.** A key "
      "schedule dispatcher must gate on the instruction the kernel executes, "
      "not on the backend id, and must have a portable fallback — otherwise a "
      "backend without an accelerated schedule produces a wrong key (SP378, "
      "D-705).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

