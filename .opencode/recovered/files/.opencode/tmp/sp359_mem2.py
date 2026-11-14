import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-686 aead_key_sane 与 key 访问器非法输入处理审查
[排查] SP358 同族——`aead_key_sane` 与 key 访问器。
[结论] 无缺陷——三重检查；访问器非法输入→NONE/AUTO/0；NULL 安全；
      `soft_core` PASS。
[判据] key 访问器对非法上下文须返回安全默认，不得读取垃圾字段。
[实测] 实现与测试均正确。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **`aead_key_sane` triple-checks (NULL, header sanity, kind == KEY) and "
    "every key accessor returns a safe default on failure: cipher -> NONE, "
    "backend -> AUTO, rounds -> 0.** An accessor that reads a header field "
    "without validating the context type reports garbage for a foreign "
    "pointer; the safe default makes the failure observable instead "
    "(SP359, D-686).\n"
)
if not s2.endswith('\n'):
    s2 += '\n'
s2 += bullets
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

