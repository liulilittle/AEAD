import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-737 aead_key_fail 错误路径清零完整性审查
[排查] SP409 候选——`aead_key_init_ex` 失败路径清零。
[结论] 无缺陷——`key_ctx` 全清零（含 schedule）；`h` 为派生常量非原始密钥；
      失败路径不可达（poison 提前拦截）。
[判据] 失败路径须清零全部原始密钥材料；派生常量可留。
[实测] key_fail 清零 384 字节上下文。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_key_fail` zeroes the whole key context (schedule included) "
      "on the encrypt-block failure path; the `h = E(K,0)` temporary is a "
      "derived per-key constant, not raw key material, and that failure "
      "path is unreachable because the poison backend is rejected earlier "
      "at `backend_resolve`.** When auditing a failure path, distinguish "
      "raw key material (must wipe) from derived constants (may stay), and "
      "check reachability — an unreachable failure path is a "
      "defence-in-depth gap, not a leak (SP410, D-737).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

