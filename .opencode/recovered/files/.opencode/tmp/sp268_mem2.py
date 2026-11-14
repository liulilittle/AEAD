import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-555 枚举成员注释必须是成员行尾注释——独立注释只在"不命名成员"时合法
[症状] 枚举体内若有独立注释行**命名成员**（如 `/* AEAD_DEMO_A is first */`
     下一行才是 `AEAD_DEMO_A`），它文档的是成员却**不在成员行上**，
     会随成员重排而漂移（SP267/SP265 的同族信号）。
[根因] 注释与成员的关联依赖**位置**，位置不对则关联断裂。
[判据] ① 成员注释必须是**成员行尾注释**；
     ② 独立注释行**不命名 `AEAD_*` 成员**时为**分组标题**（合法）；
     ③ 多行注释起始行（`/*` 无配对 `*/`）不计；
     ④ 判据：比对注释行号与成员行号，不依赖注释内容。
[实测] 27 个枚举、302 个成员，**0 漂移**（10 个独立注释全是分组标题/多行起始）。
[同族] D-552（结构体字段注释位置）、D-548（位置不当）。

## D-556 "家族名"不是"成员名"——收紧标识符前缀前必须核对命名方案
[症状] "独立注释提到成员式标识符"→ 2 处候选（`/* SHA2 family */`、
     `/* SHAKE family */`）**全是误报**：`SHA2`/`SHAKE` 是**家族名**，
     不是成员名（成员是 `AEAD_PQ_SLHDSA_SHA2_*`）。
[根因] 把"像标识符的词"当成"成员名"。
[判据] ① 判据必须用**枚举自身的命名方案**（`AEAD_[A-Z0-9_]{2,}`），
     而不是任意全大写词；② 判据：2 处候选全为误报即收紧前缀。
[实测] 收紧后 0 漂移；变异 A（禁漂移检测）KILLED。
[同族] D-554（内容语义检查误报）、D-514（符号核对误报不做门禁）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **An enum member's comment must be a trailing comment on the member's "
    "own line; a standalone comment is legal only as a group header that "
    "names no member.** Ten standalone comment lines sit inside the headers' "
    "enums — seven group headers (\"/* Capability. */\"), three multi-line "
    "openers — and zero real drift. The discriminator is whether the "
    "standalone comment names an `AEAD_*` member (drift) or not (header) "
    "(SP268, D-555).\n"
    "- **A \"family name\" is not a \"member name\" — tighten the identifier "
    "pattern to the enum's own scheme before trusting a drift signal.** "
    "\"Standalone comment mentions a member-like identifier\" flagged "
    "`/* SHA2 family */` and `/* SHAKE family */`, both false positives: "
    "the members are `AEAD_PQ_SLHDSA_SHA2_*`. Match `AEAD_[A-Z0-9_]{2,}`, "
    "not any all-caps word (SP268, D-556).\n"
)
marker = "- **A struct field's comment must be a trailing comment"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

