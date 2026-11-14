import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-618 split_members() 无跨行注释状态致续行误匹配（check-doc-enum-comments.py）
[症状] `split_members()` **逐行**调用且**无跨行注释状态** → 多行注释的
     续行（不以 `*` 开头，如 `BAR, BAZ */`）被当作成员行处理，`BAR`
     匹配 `MEMBER` → **误计为成员**。当前无害（真树全部续行以 `*` 开头）。
[根因] 逐行处理丢失注释状态；`s.startswith('*')` 守卫不覆盖不以 `*`
     开头的续行。
[判据] ① 须跟踪 `in_comment` 跨行状态，进入未闭合 `/*` 块后跳过续行；
     ② 判据：多行注释续行不得计为成员。
[实测] 真树 `members: 314`（不变）。
[同族] D-600（家族回退不跳过 inline 函数体）、D-602（注释 part 回附）。

## D-619 join_continuations 对字符串内转义安全（check-doc-macro-values.py，已排除）
[症状] `join_continuations` 的 `\\\\\\n[ \\t]*` 理论上可能误合并字符串内
     的 `\\` 后跟换行。
[排查] C 中字符串内 `\\` 是转义字符，不跟 `\\n`；行尾 `\\` 才是续行 →
     正则仅匹配行尾 `\\` → **无实际影响**。
[判据] ① 判定漏检是否致害，须确认正则不匹配字符串内转义；
     ② 判据：`\\\\\\n` 不匹配字符串内 `\\\\` 后跟换行。
[实测] 真树 0 个字符串内续行 → 不修。
[同族] D-617（`.inc` 后缀无实际影响）、D-608（漏扫 examples/）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A per-line member splitter with no cross-line comment state '
    'miscounts a multi-line comment continuation line.** A line like '
    '`BAR, BAZ */` (not starting with `*`) is processed as a member line; '
    'the comma splits it and `BAR` matches MEMBER. Track `in_comment` and '
    'skip continuation lines until `*/` (SP295, D-618).\n'
    '- **A backslash-continuation joiner is safe against in-string escapes.** '
    '`\\\\\\n[ \\t]*` only matches a backslash at end of line; an in-string '
    '`\\\\` is an escape and never followed by a newline. Verify the shape '
    'before "fixing" it (SP295, D-619).\n'
)
marker = '- **Before "fixing" a suffix blind spot'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

