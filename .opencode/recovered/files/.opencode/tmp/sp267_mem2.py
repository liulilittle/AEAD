import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-552 结构体字段注释必须是字段行的尾注释——"游离注释"是文档不落位
[症状] 结构体体内若有注释行不在任何字段行上，它**什么也不文档**，
     且会随字段重排而漂移（SP265 `AEAD_ROUND16/64` 的同族信号）。
[根因] 注释与字段的关联依赖**位置**，位置不对则关联断裂。
[判据] ① 字段注释必须是**字段所在行的尾注释**；
     ② 结构体内不在字段行上的注释行 = **游离** → FAIL；
     ③ 判据：比对注释行号与字段行号，不依赖注释内容。
[实测] 57 个结构体、208 个字段，**0 游离**。
[同族] D-548（位置不当的死重）、D-540（空集通过）。

## D-553 字段正则必须容忍 `const char *`——两词 type 会让整类字段消失
[症状] FIELD 正则要求 `type\\s+ptr`，而 `const char     *name;` 的 type 是
     **两个词**（`const char`）、`*` 前有空格 → **所有 `const char *` 字段
     被漏**（字段数 177 vs 实际 208，少 31），且 5 个**正常**尾注释被误报为
     "游离"。
[根因] 正则假设 type 是单个标识符。
[判据] ① type 必须允许 `(?:const\\s+)?` 前缀（两词 type）；
     ② 判据：正则修正后字段数应**增加**（漏检的特征），且误报应**归零**。
[实测] 修正后 208 个字段、0 游离；变异 B（丢 const 前缀）KILLED。
[同族] D-538（签名比对参数名）、D-539（数组衰减顺序）。

## D-554 注释"内容语义"检查误报率高——先证伪再决定是否做门禁
[症状] 尝试"注释提到别的字段概念"→ 3 处候选（`aead_tls_suite_info` 的
     `block_len`/`fixed_iv_len`/`explicit_len`），逐一核对后**全是误报**：
     注释描述的是**取值含义**（"1 for stream/AEAD"、"1.3: full IV"），
     不是别的字段。
[根因] 词面重合 ≠ 语义错位。
[判据] ① 注释**内容**的语义检查误报率高时，**不做门禁**；
     ② 改用**位置/结构**不变量（可验证、零误报）；
     ③ 判据：3 处候选全为误报即证伪该方向。
[实测] 改用"注释必须在字段行上"的位置不变量后 0 误报。
[同族] D-514（符号核对误报不做门禁）、D-534（分组核对过度报告）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **A struct field's comment must be a trailing comment on the field's "
    "own line — a comment line inside the struct that is not on a field line "
    "documents nothing and drifts.** Compare the comment's line number "
    "against the field's; do not rely on the comment's content. This is the "
    "same signal as a macro sitting in the wrong section (SP267, D-552).\n"
    "- **A field regex must tolerate a two-word type (`const char *name`); "
    "a single-identifier assumption silently drops the whole class.** "
    "Requiring `type\\s+ptr` missed every `const char *` field (177 fields "
    "found vs 208 real) and made five normal trailing comments look "
    "\"detached\". Allow `(?:const\\s+)?` before the type, and treat a "
    "field-count INCREASE after a regex fix as the tell that something was "
    "being dropped (SP267, D-553).\n"
    "- **When a comment-content check produces only false positives, drop "
    "the approach rather than tuning it — switch to a positional invariant.** "
    "\"Comment mentions another field's concept\" flagged three "
    "`aead_tls_suite_info` fields, all of which were describing their own "
    "values (\"1 for stream/AEAD\"). Lexical overlap is not semantic "
    "misplacement; three-for-three false positives falsifies the direction "
    "(SP267, D-554).\n"
)
marker = "- **A function-like macro that shifts by a parameter"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

