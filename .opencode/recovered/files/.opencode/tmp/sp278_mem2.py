import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-580 幽灵函数名静默跳过（check-doc-signatures.py）
[症状] 文档内联头文件**不存在的函数名**（幽灵函数）→ `if n not in hdr:
     continue` **静默跳过**（与 D-571/D-573/D-577/D-578 同族）。
[根因] "文档提到的名字头文件没有"被当成"不属于本门禁范围"。
[判据] ① 文档内联的函数名必须在头文件中存在，否则 **FAIL** 并点名；
     ② 判据：幽灵函数夹具必须 FAIL。
[实测] 修法后幽灵函数 → rc=1 FAIL。
[同族] D-578（幽灵宏）、D-571（空集静默跳过）、D-573（静默接受）。

## D-581 DECL 正则匹配散文与注释后声明（过度触发）
[症状] 直接修幽灵函数后真树出现 **79 误报**——`DECL` 正则匹配散文小写词
     （`modes`/`context`/`time`/`of`/`defect`），以及注释 `*/` 后的声明
     （`variant (RFC 8032 §5.2) */\\naead_status aead_ed448ph_sign(...)`
     → `variant` 被当成函数名）。
[根因] ① `DECL` 在整篇 markdown 上跑，散文中的 `word(...)` 也匹配；
     ② `DECL` 的 `ret` 组非贪婪，注释后声明被误匹配。
[判据] ① 门禁必须只扫 fenced code block（新增 `code_blocks()`）；
     ② 块内先 `strip_comments` 再跑 `DECL`；
     ③ 判据：真树误报必须为 0。
[实测] 修法后真树 `semantic signature mismatches: 0`。
[同族] D-565（扫描范围错报 0）、D-568（夹具形同虚设）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A doc that inlines a function name the header does not declare is a '
    'ghost: FAIL it.** `check-doc-signatures.py` skipped any name absent from '
    'the headers, so a stale doc name survived silently (SP278, D-580).\n'
    '- **A declaration regex run over a whole markdown file matches prose and '
    'comment-adjacent text: restrict it to fenced code blocks and strip '
    'comments inside each block first.** Fixing the ghost-function blind spot '
    'produced 79 false positives because DECL matched lowercase words in '
    'sentences and the word before a `*/` before a real declaration. Scan '
    'only code blocks, and `strip_comments(block)` before matching '
    '(SP278, D-581).\n'
)
marker = '- **A doc that inlines a macro name the header does not define'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

