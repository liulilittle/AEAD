import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-651 套件状态分类 vs 阻止排查（无缺陷，设计如此）
[排查] `aead_tls_suite_status` 是否有调用者据此阻止套件选用。
[结论] 纯报告函数（无调用者阻止）；套件选择由应用层负责，库提供记录层
     能力（RC4/3DES 路径存在），不提供协商。设计如此。
[判据] 分类与执行须分离：库报告状态，应用层决定选用。
[实测] 无调用者分支于 DEPRECATED/DISCOURAGED。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`aead_tls_suite_status` reports but does not block.** The library '
    'provides record-layer capability (RC4/3DES paths exist for testing/'
    'interop); the application layer owns suite selection (SP324, D-651).\n'
)
marker = '- **`aead_tls_suite_status()` classifies suites by RFC '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

