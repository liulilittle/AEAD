import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP259：内联宏值门禁 + 未使用公共宏报告——新增 `check-doc-macro-values.py`'
    '（文档内联的 `#define` 值必须与头文件一致）：**142 个全部一致**，'
    '证明 SP248 漂移 2 的修复经受住时间检验。'
    '新增 `check-doc-macro-usage.py`（报告"定义了但无处使用"的公共宏）：'
    '**10 个**（`AEAD_HKDF_MAX_OUT_BYTES`、`AEAD_POLY1305_KEY_BYTES` 等）——'
    '**报告而非失败**（可能是有意的 API 面）。'
    '**三处探针缺陷**（都是过度报告）：`AEAD_` 前缀匹配全部 364 个宏；'
    '头文件卫哨（`_H`）被当作缺失成员；跨头文件分组（`AEAD_STREAM_CTX_*` vs '
    '`AEAD_STREAM_ALIGN` 不同概念）。修正后 8 处误报 → **0 真实漂移**。'
    '**变异 2/2 KILLED**（B 首轮 SURVIVED：注释放错侧，修正后 KILLED）。'
    'build/SP259-INLINE-MACRO-VALUES.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP259 — 内联宏值门禁 + 未使用公共宏报告
**门禁 1**：`check-doc-macro-values.py`——文档内联的 `#define` 值必须与头文件
一致。**PASS：142 个全部一致**（SP248 漂移 2 的修复经受住时间检验）。
**门禁 2（报告）**：`check-doc-macro-usage.py`——报告"定义了但无处使用"的
公共宏：**10 个**（`AEAD_HKDF_MAX_OUT_BYTES`、`AEAD_POLY1305_KEY_BYTES`、
`AEAD_TLS_HRR_RANDOM_BYTES` 等）。**报告而非失败**（可能是有意的 API 面）。
**三处探针缺陷**（都是过度报告）：
① `AEAD_` 前缀匹配全部 364 个宏 → 只处理 3..12 成员的小组且要求内联严格多数；
② 头文件卫哨（`_H`）被当作缺失成员 → 排除 `_H`/`_INCLUDED`；
③ 跨头文件分组（`AEAD_STREAM_CTX_*` vs `AEAD_STREAM_ALIGN` 不同概念）
→ 分组限定单一头文件。
修正后 8 处误报 → **0 真实漂移**（三个"候选"经查都是未使用宏或不同概念）。
**自测**：值一致 rc=0 / 值不同 rc=1 且点名 / 未定义宏跳过 / 注释差异忽略。
**变异 2/2 KILLED**：A（禁用值比较）；B（禁用注释剥离）——
**首轮 SURVIVED**：夹具把注释放头文件侧（`header_defines()` 已剥离整文件注释），
改到文档侧后 KILLED（同 SP251/252/255 的"变异存活先确认覆盖"教训）。
报告 `build/SP259-INLINE-MACRO-VALUES.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

