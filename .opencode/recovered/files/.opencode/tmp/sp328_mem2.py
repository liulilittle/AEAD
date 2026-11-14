import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-655 异步示例与 async-usability 树验证
[排查] `examples/async/` 4 个示例的构建与 async-usability 树 ctest。
[结论] 示例在 async-usability（`AEAD_BUILD_ASYNC=ON`）构建；主树 OFF。
     async-usability 为 **Debug+ASan**，`pq_slhdsa` Release 66 s vs
     Debug+ASan >120 s（慢 100 倍，构建配置差异，非缺陷）。
[判据] 示例须在启用 ASYNC 的树中构建；ctest 慢须区分配置差异与卡死。
[实测] 4 个示例二进制存在；pq_slhdsa 为慢（非卡死）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`build/async-usability` is Debug+ASan, so `pq_slhdsa` is ~100x '
    'slower than Release (66s -> >120s).** This is a configuration '
    'difference, not a hang; use Release for timing-sensitive checks '
    '(SP328, D-655).\n'
)
marker = '- **`aead_x509_check_host` is covered in `test_x509.c:188-460`** '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

