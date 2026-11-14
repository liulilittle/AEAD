import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP279：白名单静默扩充与短成员名盲区——'
    '① `check-doc-pair-consistency.py` 的 whitelist **未验证**'
    '（可被静默扩充，加入不差异的块）→ 新增 `differing` 计算 + '
    '`extra = wl - differing` 验证；'
    '② `check-doc-enum-comments.py` 的 `MEMBERISH` 正则 `{2,}` 漏短成员名 '
    '（`AEAD_B`）→ 改 `+`。**两处自测缺陷（关键）**：'
    '初版 `printf '%s\\n' "$FIX/gate.py"` 把**文件名**当内容 sed → '
    '改 `sed ... "$FIX/gate.py"`；初版 `mut3` 基于已含 `{0}` 的 `mut2` 生成 → '
    '改基于原始 `mut`。**变异 2/2 KILLED**。'
    'build/SP279-WHITELIST-VERIFICATION-AND-SHORT-MEMBER-NAMES.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP279 — 白名单静默扩充与短成员名盲区
**盲区**：① `check-doc-pair-consistency.py` 的 whitelist **未验证**
（可被静默扩充，加入不差异的块）→ 探针 whitelist `{0}` 但块 0 不差异 →
旧行为 PASS；② `check-doc-enum-comments.py` 的 `MEMBERISH = \\bAEAD_[A-Z0-9_]{2,}\\b`
要求 ≥2 字符 → `AEAD_B` 不匹配 → `/* Documents the AEAD_B member. */`
被当成 group header → PASS。真树 whitelist 恰好匹配（`actual=[1] whitelist=[1]`）。
**修法**：① 计算 `differing`（真实差异块），验证 `extra = wl - differing` 为空；
② `MEMBERISH` 正则 `{2,}` → `+`。
**自测八项**：pair-consistency 四项（真树 PASS / whitelist 不差异 FAIL /
索引陈旧 FAIL / 真实差异 FAIL）+ enum-comments 四项（真树 PASS /
`AEAD_B` FAIL / `AEAD_LONG` FAIL / group header PASS）。
**两处自测缺陷（关键）**：初版 `printf '%s\\n' "$FIX/gate.py"` 把**文件名**
当内容 sed → 改 `sed ... "$FIX/gate.py"`；初版 `mut3` 基于已含 `{0}` 的
`mut2` 生成 → 改基于原始 `mut`。
**变异 2/2 KILLED**：A（whitelist 未验证）/ B（`MEMBERISH` 要求 2+ 字符）。
**C0**：无 C 代码改动；两个门禁真树 PASS；17 个门禁全部 PASS。
报告 `build/SP279-WHITELIST-VERIFICATION-AND-SHORT-MEMBER-NAMES.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

