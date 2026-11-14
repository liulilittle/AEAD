import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-594 多行声明支持需 decl_lines 集合 + 回退扩展（SP284 重设计）
[症状] SP283 修复尝试中，家族链回退用 `DECL.match(lines[j])`（单行）判断
     "前一行是否声明"，多行声明的续行不匹配 → 断链 → 134~415 误报。
[根因] ① 续行不是声明首行，单行匹配失败；② 空行/`#define`/`typedef`
     在注释与声明间时，回退逻辑未区分"延续"与"打断"。
[判据] ① `DECL` 加 `re.M` + `finditer(text)` 跨行匹配；
     ② `decl_lines` 集合记录声明**全部行**（首行到末行）整体跳过；
     ③ 回退扩展：空行不打断、`#define` 紧邻注释延续（块整体跳过）、
     `typedef`/`struct` 跳过（含函数指针 `);` 末行）；
     ④ 判据：真树 `no header comment` 必须为 0（无误报）。
[实测] 修法后 `decl_total: 543`、`no header comment: 0`、PASS。
[同族] D-591（单行匹配漏检）、D-592（家族链断链）。

## D-595 原门禁的 31 个"未文档化"是误报（SP283 结论纠正）
[症状] SP283 报告"31 个真实未文档化 API"（`in_docs=False`）——实际是
     **原门禁单行匹配的误报**：多行声明的续行被误判为"非声明" →
     回退断链 → 同一注释块覆盖的连续声明被误报为未覆盖。
[根因] SP283 的"真实缺陷"结论基于**未修复的家族链回退逻辑**（134~415 误报
     中混入的 31 个 `in_docs=False`）——误报与真实缺陷无法区分。
[判据] ① 修复家族链回退后，`in_docs=False` 计数必须**重新核验**；
     ② 判据：`undocumented: 0`（新版真树）证明 31 个是误报。
[实测] SP284 修法后 `undocumented: 0`——31 个"未文档化"全部消失。
[同族] D-558（扩大扫描范围致 151 误报）、D-581（DECL 过度触发）。

## D-596 多行 detached 检测需排除 #define 行内注释（SP284）
[症状] Pass 1 新增多行 detached 检测后，`aead_kdf.h` 479 报 detached——
     因 `lines[start-2]` 是 `#define ... /* ... */`（以 `*/` 结尾）→
     `endswith('*/')` 为真 → 误报。
[根因] `#define` 行的 `*/` 是**行内注释**，非注释块尾。
[判据] ① `start - 2` 必须**非 `#` 指令**（`not startswith('#')`）；
     ② 判据：`#define` 行后的声明不得报 detached。
[实测] 修法后真树 `detached: 0`；删除 `aead_kdf.h` 450 空行（真实 detached）。
[同族] D-590（断言被 tail -1 截断）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **Multi-line declaration support needs a `decl_lines` set and an '
    'extended walk-back.** Record every line of every declaration (start '
    'through end) so the family chain skips continuations as a unit; treat '
    'blank lines, `#define` runs directly under a comment, and typedef/'
    'struct definitions as family continuations, not boundaries '
    '(SP284, D-594).\n'
    '- **A "31 undocumented APIs" finding can be an artefact of the very bug '
    'you are fixing.** SP283 reported 31 real gaps from a gate whose '
    'walk-back broke on continuation lines; once the walk-back was correct '
    'the count dropped to 0. Re-verify any coverage finding against the '
    'fixed gate before treating it as real (SP284, D-595).\n'
    '- **A `#define` line ending in `*/` is not a comment-block terminator.** '
    'A multi-line detached check that tests `endswith("*/")` on the line '
    'above the blank will fire on a macro with a trailing comment. Exclude '
    '`#` directive lines explicitly (SP284, D-596).\n'
)
marker = '- **A declaration regex applied with `re.match` per line'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

