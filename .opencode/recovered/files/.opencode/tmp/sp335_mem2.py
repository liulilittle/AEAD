import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-662 KAT 向量一致性验证与 camellia 文档补全
[排查] 13 个 KAT header 的 COUNT 宏 vs `vectors_index.md` 记录。
[结论] 13/13 全部一致（mismatches: 0）；合计 179 一致。
      `kat_camellia.h`（243 条）**未记录** → 补表项 + 合计 422 +
      修正 gen-kats 声明（camellia 由独立生成器生成）。
[判据] 文档记录的向量条数须与实际 COUNT 一致；例外须在文档声明。
[实测] 修复后 13+1 个 header 全部有记录；18 门禁 PASS。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`vectors_index.md` omitted `kat_camellia.h` (243 vectors) from its '
    'summary table and total (179 -> 422), and claimed `gen-kats.py` '
    'recomputes every vector although Camellia is generated separately.** '
    'Verify a documented vector count by compiling a probe that prints the '
    '`sizeof`-based COUNT macro, not by trusting the table; and when a '
    'generator claims full coverage, check whether an algorithm is excluded '
    '(SP335, D-662).\n'
)
marker = '- **`vectors_index.md` documented `/tmp/aead-docs/` '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

