import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-681 aead_memxor 调用点契约扫描
[排查] SP353 未验证项——`aead_memxor` 调用点。
[结论] 无缺陷——`src/` 无调用（公开 API）；契约「不得重叠」已文档化。
[判据] 公开 API 的重叠限制须在文档声明；调用点须遵守。
[实测] 契约已文档化；测试调用合规。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`aead_memxor` has no production caller (public API only), and its '
    'non-overlap requirement is documented in `docs/api/aead_common.en.md` '
    'and the header.** A memory helper with an overlap restriction must '
    'state it in both the header and the API docs; the test\'s `dst == src` '
    'case exercises a full-overlap boundary that the contract technically '
    'excludes (SP354, D-681).\n'
)
marker = "- **`aead_memxor` guards NULL before the loop and its header states "
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

