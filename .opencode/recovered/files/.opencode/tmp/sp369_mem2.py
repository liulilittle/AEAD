import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-696 测试钩子审查（use_counts / force_poison / note_use）
[排查] SP368 同族——`aead_backend_hooks.c` 计数器/poison 钩子。
[结论] 无缺陷——计数器表 13 项 + OOB 钳制到 AUTO；poison id 0xFF 在表外；
      force_poison opt-in（无钩子→NOT_SUPPORTED）；原子递增 RELAXED；
      armed/disarm 配对；测试覆盖完整。
[判据] 计数器表须按 AEAD_BACKEND_COUNT 定长；OOB id 须钳制不得越界；
      测试钩子行为须 opt-in（默认构建不得含失败路径）。
[实测] 13 项表；OOB→AUTO；无钩子→NOT_SUPPORTED。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_backend_hooks.c` is correct on every invariant: the counter "
    "table is `AEAD_BACKEND_COUNT` entries, `note_use` clamps out-of-range ids "
    "to AUTO (index 0, which absorbs the 0xFF poison id), and "
    "`force_poison` is opt-in — NOT_SUPPORTED without `AEAD_ENABLE_TEST_HOOKS`.** "
    "A test hook that is live in a shipped build is a vulnerability, not a "
    "feature; a counter table indexed by an unclamped backend id is an OOB "
    "write. Check both the table size and the opt-in guard, not just the "
    "function names (SP369, D-696).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

