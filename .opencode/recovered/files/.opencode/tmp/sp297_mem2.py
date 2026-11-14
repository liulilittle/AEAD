import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-622 all_text() 漏扫 include/aead/ 致跨头使用被误报（check-doc-macro-usage.py）
[症状] `all_text()` 扫 `src/tests/bench/examples/docs/scripts`，**不扫
     `include/aead/`** → 一个**仅在另一个公共头文件中使用**的宏会被误报
     "未使用"。当前无害（真树 0 个此类宏）。
[根因] 扫描根未含 `include/aead`；公共头文件之间的使用不计入。
[判据] ① 扫描根须含 `include/aead`（各宏自身头文件仍跳过）；
     ② 判据：仅在另一公共头文件使用的宏不得报为未使用。
[实测] 真树仍 PASS（10 个未使用宏全白名单）。
[同族] D-616（漏扫 docs/guide/）、D-615（漏扫 docs/guide/）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A "used nowhere" scan that skips `include/aead/` misreports a macro '
    'used only by another public header as dead API.** Add `include/aead` to '
    'the scan roots (each macro\'s own header is still skipped by basename) '
    '(SP297, D-622).\n'
)
marker = '- **A "used nowhere" scan must include every directory'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

