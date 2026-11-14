import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-582 白名单未验证可被静默扩充（check-doc-pair-consistency.py）
[症状] whitelist 条目**未验证**——加入不差异的块后门禁仍 PASS。
     探针：whitelist `{0}` 但块 0 不差异 → 旧行为 PASS。
[根因] 白名单只被"读取"（`k not in WHITELIST`），从未被"验证"。
[判据] ① 计算真实差异块 `differing`；② 验证 `extra = wl - differing` 为空；
     ③ 非空 → FAIL（stale or silently expanded）；
     ④ 判据：不差异的 whitelist 条目必须 FAIL。
[实测] 修法后探针 → rc=1 FAIL；真树 whitelist 恰好匹配（`actual=[1] whitelist=[1]`）。
[同族] D-573（静默接受）、D-577（无分发器静默通过）。

## D-583 MEMBERISH 正则 {2,} 漏短成员名（check-doc-enum-comments.py）
[症状] `MEMBERISH = \\bAEAD_[A-Z0-9_]{2,}\\b` 要求 ≥2 字符 →
     `AEAD_B` 不匹配 → `/* Documents the AEAD_B member. */` 被当成
     group header → PASS。
[根因] 命名约定的最短成员名是 1 字符（`AEAD_A`/`AEAD_B`），正则要求 2+。
[判据] ① `MEMBERISH` 必须允许单字符（`+` 而非 `{2,}`）；
     ② 判据：短成员名的分离注释必须 FAIL。
[实测] 修法后 `AEAD_B` 分离注释 → rc=1 FAIL；真树仍 PASS（0 drift）。
[同族] D-575（正则 \\} 必需）、D-576（${1:-} 不识别）。

## D-584 自测脚本把文件名当内容 sed（SP279 自测缺陷）
[症状] 自测用 `printf '%s\\n' "$FIX/gate.py" | sed ...` → 打印**文件名**
     而非文件内容 → `SyntaxError: invalid syntax`（把文件名当 Python 代码）。
[根因] `printf '%s\\n' "$var"` 打印变量值（文件名），不是文件内容。
[判据] ① 需要文件内容时用 `sed ... "$file"` 或 `cat "$file"`；
     ② 判据：sed 替换后必须 `python3 -c "import ast; ast.parse(...)"` 验证语法。
[实测] 改为 `sed ... "$FIX/gate.py"` 后自测 PASS。
[同族] D-570（变异必须破坏退出路径）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A whitelist that is only read, never verified, can be silently '
    'expanded.** `check-doc-pair-consistency.py` suppressed blocks listed in '
    'WHITELIST without checking that those blocks actually differ, so adding a '
    'non-differing index would hide a future real drift. Compute the real '
    'differing set and FAIL on `whitelist - differing` (SP279, D-582).\n'
    '- **A naming-convention regex must accept the shortest legal name.** '
    '`MEMBERISH = \\bAEAD_[A-Z0-9_]{2,}\\b` missed one-character members '
    '(`AEAD_B`), so a detached member comment passed as a group header. Use '
    '`+` (one or more), not `{2,}` (SP279, D-583).\n'
    '- **`printf \'%s\\n\' "$file"` prints the file NAME, not its contents.** '
    'A selftest that piped that into sed produced a SyntaxError from the '
    'filename being parsed as Python. Use `sed ... "$file"` or `cat "$file"`, '
    'and validate the result with `ast.parse` (SP279, D-584).\n'
)
marker = '- **A doc that inlines a function name the header does not declare'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

