import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-538 文档内联签名必须逐参数比对——`...` 缩写与参数名差异是噪声，参数个数/类型/顺序才是信号
[症状] 文档内联的原型与头文件"看起来一样"，但 `aead_rsa_v15_encrypt_seed`
     文档写 6 参数、头文件 7 参数（**缺 `seed_len`**），调用方按文档写会参数错位。
[根因] 只查"函数名存在"不查"签名一致"。
[判据] ① 文档内联原型必须做**逐参数比对**（个数、类型、顺序），
     参数名差异是噪声（文档常省略参数名或用更短的名字）；
     ② `...` 缩写原型**跳过并计数**，不误报；
     ③ 数组参数必须做**衰减等价**（`uint8_t sig[64]` == `uint8_t *sig`）；
     ④ 宏值必须归一（`AEAD_ED25519_SIG_BYTES` == `64`）；
     ⑤ 判据：比对前先剥参数名、先做数组衰减、先归一宏值——顺序错了会
     把 `const uint8_t sk_seed[16]` 变成 `const uint8_t`（丢 `*`），
     制造假漂移。
[实测] 修正 5 个探针缺陷后 74 处报告 → **0 真实漂移**；26 处真实漂移已修。
[同族] D-535（未使用是报告）、D-537（白名单自检）。

## D-539 数组衰减必须先于参数名剥离——顺序错了会丢类型
[症状] `const uint8_t sk_seed[16]` 先剥名（`NAME_TAIL_MID` 把
     `sk_seed[16]` 一起删掉）再补 `*`，得到 `const uint8_t`（丢 `*`），
     与头文件 `const uint8_t *sk_seed` 不匹配 → 假漂移。
[根因] 把"名字"和"数组后缀"当成两个独立可分离的部分。
[判据] ① 数组参数的**名字在数组后缀里**，必须整体替换
     （`name[size]` → `*`）；② 先做数组衰减，再做普通参数名剥离；
     ③ 判据：若一个参数含 `[...]`，它的名字不可能单独剥出。
[实测] 修正顺序后 4 处假漂移归零。
[同族] D-538（签名比对）、D-520（正则陷阱）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **Inlined doc prototypes must be compared parameter-by-parameter — "
    "parameter-name differences are noise; count/type/order are signal.** "
    "`aead_rsa_v15_encrypt_seed` was documented with 6 parameters while the "
    "header takes 7 (missing `seed_len`), so a caller writing from the docs "
    "would shift arguments. Rules: strip parameter names, treat `...` "
    "abbreviations as skipped-and-counted, normalise array decay "
    "(`uint8_t sig[64]` == `uint8_t *sig`) and macro values "
    "(`AEAD_ED25519_SIG_BYTES` == `64`); and order the passes correctly — "
    "array decay BEFORE name stripping, or `const uint8_t sk_seed[16]` "
    "becomes `const uint8_t` and the star is lost (SP261, D-538/D-539).\n"
)
marker = "- **A self-referential scanner must exclude itself"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

