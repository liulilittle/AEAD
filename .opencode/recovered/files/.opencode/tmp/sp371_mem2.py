import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-698 env 强制语义审查（apply_env / env_status / FORCE_BAD）
[排查] SP370 同族——env 解析结果与 resolve 拒绝路径一致性。
[结论] 无缺陷——apply_env 五类结果一致；FORCE_BAD(0x7F)→forced_get 映射
      AUTO；env_status 先 init 后返回；resolve env 检查优先于 requested 分支；
      env 失败时 forced/env_status 一致。
[判据] env 失败须同时置 forced=坏值与 env_status=错误，且 resolve 须先查
      拒绝；坏值不得被 latch。
[实测] 五类结果一致；FORCE_BAD→AUTO；env 检查优先。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_cpu_apply_env` maps every failure to a consistent pair "
      "(`g_forced = AEAD_FORCE_BAD` + `g_env_status = BACKEND_UNAVAILABLE`), "
      "and `aead_cpu_forced_get` maps FORCE_BAD back to AUTO so a bad value is "
      "never latched; `aead_backend_resolve` checks env_status before the "
      "requested branch.** An env force that sets one state but not the other "
      "either silently latches a bad backend or refuses a good one — verify the "
      "pair and the check order, not just the parse (SP371, D-698).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

