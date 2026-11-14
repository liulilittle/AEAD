import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-534 分组核对的三处过度报告：前缀太宽、卫哨当成员、跨头文件
[症状] 自动化"文档内联的宏组是否完整"时出现 8 处误报：
     ① `AEAD_` 前缀匹配全部 364 个宏（内联 2、缺 362）；
     ② `AEAD_DIGEST_H` 等**头文件卫哨**被当作"文档缺失的成员"；
     ③ `AEAD_STREAM_` 跨头文件匹配 `AEAD_STREAM_CTX_*`（aead.h）与
     `AEAD_STREAM_ALIGN`（aead_aead.h）——不同概念。
[根因] 分组键（最长 `_` 前缀）与分组范围（全部头文件）都太宽。
[判据] ① 分组必须**限定单一头文件**（同名前缀在不同头文件可能是不同概念）；
     ② 排除头文件卫哨（`_H`/`_INCLUDED` 结尾）；
     ③ 只处理**小组**（3..12 成员）且要求文档**内联了严格多数**
     （`have*2 > total`），避免"提到一个常量就要求整组"；
     ④ 判据：修正后误报必须降到 0，否则门禁不可用。
[实测] 修正后 8 处误报 → **0 真实漂移**（三个"候选"经查都是未使用宏/不同概念）。
[同族] D-509（glob 盲区）、D-514（符号核对误报不做门禁）。

## D-535 "未使用"是报告不是失败——公共 API 面可能有意保留
[症状] 扫出 10 个"定义了但无处使用"的公共宏，若直接判失败会逼人删除；
     但公共宏可能是**有意的 API 面**（调用方明天可能用）。
[根因] 把"当前无人用"当成"应该删除"。
[判据] ① 未使用的**公共** API 只能**报告**，不能判失败——
     删除需有理由（如"内部实现细节误放在公共头"）；
     ② 未使用的**内部**宏（`src/` 内）可以更严格；
     ③ 判据：报告必须说明"这是报告不是失败"，且给出删除所需的证据标准。
[实测] 10 个未使用公共宏以报告形式输出（`check-doc-macro-usage.py`）。
[同族] D-514（符号核对误报不做门禁）、D-516（不适用 vs 遗漏）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **A group-completeness check needs three scopes or it over-reports.** "
    "Grouping macros by their longest `_` prefix matched all 364 `AEAD_*` macros "
    "(so 'inlines 2, misses 362' looked like drift), counted header guards "
    "(`..._H`) as missing members, and matched `AEAD_STREAM_CTX_*` (aead.h) with "
    "`AEAD_STREAM_ALIGN` (aead_aead.h) — different concepts in different headers. "
    "Scope groups to one header, exclude guards, and only flag small groups (3–12) "
    "where the doc inlines a strict majority; after that the false positives drop "
    "to zero (SP259, D-534).\n"
    "- **\"Unused\" is a report, not a failure — public API surface may be "
    "deliberate.** Ten public macros are defined but referenced nowhere in src/, "
    "tests/, bench/, docs/ or scripts/. Treating that as a build failure would "
    "pressure deletion of macros a caller may need tomorrow. Report them, state "
    "plainly that it is a report, and require a reason before removing any "
    "(SP259, D-535).\n"
)
marker = "- **An individual cap does not bound a product.**"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

