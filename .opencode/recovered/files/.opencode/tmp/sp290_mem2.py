import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-607 header_defines() 不合并续行致宏值截断（check-doc-macro-values.py）
[症状] `AEAD_VERSION_NUMBER` 值跨两行（`\\` 续行）→ `header_defines()` 只
     捕获 `\\` → 若文档内联该宏 → 比较对象是 `\\` → **误报不匹配**。
     当前无害（无文档内联）。
[根因] `[^\\n]+` 不跨行；未合并反斜杠续行。
[判据] ① 值捕获前必须合并 `\\\\\\n[ \\t]*` 续行；
     ② 判据：`AEAD_VERSION_NUMBER` 的存储值不得为 `\\`。
[实测] 修正后存储完整值 `AEAD_VERSION_MAKE(...)`。
[同族] D-599（逐行 `.match()` 漏检跨行 inline 声明）、D-603（`\\s*` 跨行）。

## D-608 all_text() 漏扫 examples/（check-doc-macro-usage.py，潜在缺陷）
[症状] `all_text()` 扫 `src/tests/bench/docs/scripts`，**漏扫 `examples/`**
     → 一个仅在 `examples/` 使用的公共宏会被误报为"未使用"。
[根因] `SOURCE_DIRS` 未含 `examples`。
[判据] ① `all_text()` 须扫 `examples/`；
     ② 判据：`examples/` 中的宏引用须计入"已使用"。
[实测] 当前 `examples/` 引用 0 个公共宏 → 无害；但属结构性缺陷。
[同族] D-607（值截断）、D-604（探针漏扫）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A `[^\\n]+` value capture silently truncates a backslash-continued '
    'macro.** `AEAD_VERSION_NUMBER` spans two lines; the gate stored `\\` as '
    'its value, so any doc inlining the real expression would be reported as '
    'a mismatch. Join `\\\\\\n[ \\t]*` before matching (SP290, D-607).\n'
    '- **A "used nowhere" scan must include every directory that can contain '
    'a caller.** `check-doc-macro-usage.py` scans src/tests/bench/docs/'
    'scripts but not `examples/`, so a macro used only by an example would be '
    'reported as dead API. Harmless today (examples/ references no public '
    'macro) but structurally wrong (SP290, D-608).\n'
)
marker = '- **An enum value parser that accepts only'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

