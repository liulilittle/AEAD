import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-545 跳过必须基于条目级——块级跳过会静默漏检整类对象
[症状] `check-doc-typedefs.py` 初版用 `if '{' in blk: continue` 跳过含结构体的
     代码块，而 `ctx_owner` 别名与结构体**同块** → **0 个 typedef 被识别**
     （假阴性），门禁报 "0 checked" 且 PASS。
[根因] 把"块里有结构体"当成"块里没有 typedef"。
[判据] ① 跳过判断必须基于**条目级**（逐条正则/解析），不能基于**块级**；
     ② 一块里可以同时有结构体与 typedef，块级跳过会连带漏掉后者；
     ③ 判据：正则本身不含 `{}` 就天然排除结构体，无需块级跳过。
[实测] 改为逐条匹配后 17 个 typedef 全识别。
[同族] D-540（空集通过）、D-536（自我引用）。

## D-546 普通 typedef 的全部契约是底层类型——无函数体可查
[症状] 文档内联的 `typedef ctx_owner<...> key;` 若只查名字存在性，
     会漏掉 `ctx_owner<aead_key, aead_key_clear, 64>`（头文件是
     `AEAD_KEY_BYTES`）这类**底层类型漂移**。
[根因] 把 typedef 当成"名字存在即可"。
[判据] ① 普通 typedef（无 struct/enum 体）的**全部契约是底层类型**；
     ② 必须做**空白归一化后逐字符比对**；
     ③ 判据：`ctx_owner<..., 64>` 与 `ctx_owner<..., AEAD_KEY_BYTES>`
     文本不同即漂移（不展开宏）。
[实测] 17 个 typedef 底层类型全部一致；变异 D（禁空白归一化）KILLED。
[同族] D-538（签名比对）、D-543（枚举值解析）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **Skip at the item level, never at the block level — a block-level "
    "skip silently drops every other kind of object in the same block.** The "
    "typedef gate first skipped any code block containing `{`, but the "
    "`ctx_owner` aliases share a block with struct definitions, so it "
    "recognised 0 typedefs and passed on an empty set. A regex that simply "
    "excludes `{}` from the matched type removes struct/enum bodies without "
    "any block-level skip (SP264, D-545).\n"
    "- **A plain typedef's whole contract is its underlying type — there is "
    "no body to check.** Checking only that `typedef ctx_owner<...> key;` "
    "names something in the header misses `ctx_owner<aead_key, aead_key_clear, "
    "64>` against a header `AEAD_KEY_BYTES`. Normalise whitespace and compare "
    "the type text character by character; do not expand macros "
    "(SP264, D-546).\n"
)
marker = "- **Enum members are a set"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

