import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-614 code_only() 不剥离 # 注释致翻译被视为代码差异（check-doc-pair-consistency.py）
[症状] `code_only()` 只剥离 `/* */`、`//`、`*` 行——**不剥离 `#` 注释**
     （CMake/shell 块）→ `# C++ (pulls in aead)` vs `# C++（自动带 aead）`
     被视为代码差异。
[根因] 注释剥离未覆盖 `#`（CMake/shell 注释）。
[判据] ① `#` 注释（行首或空白后）必须剥离；
     ② 判据：`#` 翻译差异不得报为代码差异。
[实测] 剥离后 quickstart block 4 无差异。
[同族] D-607（值截断）、D-601（MEMBER 漏检同行多成员）。

## D-615 dirs 漏扫 docs/guide/ 致 6 对 en/zh 从未检测（check-doc-pair-consistency.py）
[症状] `dirs` 只扫 `docs/api` 与 `docs`——**漏扫 `docs/guide/`**（6 对
     en/zh）→ `docs/guide/quickstart` 的差异从未被检测。
[根因] `dirs` 硬编码两个目录，未含 `docs/guide`。
[判据] ① `dirs` 须含所有含 en/zh 对的目录；
     ② 判据：`docs/guide/` 的 6 对必须被扫描。
[实测] 增加后 `35 → 41` 对，6 对 guide 文档 0 差异。
[同族] D-608（`all_text()` 漏扫 examples/）、D-604（探针漏扫）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A comment stripper that handles `/* */` and `//` but not `#` treats '
    'a translated CMake/shell comment as a code difference.** The quickstart '
    'pair differed only in `# C++ (pulls in aead)` vs `# C++（自动带 aead）`. '
    'Strip `(^|\\s)#[^\\n]*$` (SP293, D-614).\n'
    '- **A hardcoded scan-directory list silently misses new subdirectories.** '
    '`check-doc-pair-consistency.py` scanned `docs/api` and `docs` but not '
    '`docs/guide/`, so 6 en/zh pairs were never compared. Enumerate every '
    'directory that holds pairs (35 -> 41) (SP293, D-615).\n'
)
marker = '- **A Usage-line parser that reads only the first line'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

