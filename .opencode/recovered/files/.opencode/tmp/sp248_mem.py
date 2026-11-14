import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = (
    '- SP248：en/zh 文档代码块一致性——34 对文档逐块"仅代码"对比，'
    '发现**两处真实漂移**：① zh `aead_chacha20.zh.md:107` 类型名多一个 `a`'
    '（`aeada_chacha20_ctx`，真实为 `aead_chacha20_ctx`）；'
    '② en `aead_tls_handshake.en.md` 内联的里程碑常量过期（4 个 vs 头文件 7 个，'
    '缺 `C_HS/S_HS/C_AP/S_AP`）。其余 11 处差异均为合法翻译（注释/标点/刻意省略）。'
    '新增回归门禁 `scripts/check-doc-pair-consistency.py`（剥注释后比代码，'
    '白名单记录刻意差异）：**34 对 PASS**。'
    '自测三夹具（真树/拼写漂移/仅注释）+ 变异 2/2 KILLED。'
    '另尝试"文档符号存在性"自动核对，678→20 个假阳性全部人工判为误报'
    '（环境变量/内部符号/结构体名/头文件名），**不适合做自动门禁**。'
    'build/SP248-DOC-PAIR-CONSISTENCY.md。\n'
)
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP248 — en/zh 文档代码块一致性：两处真实漂移与回归门禁
**对比**：34 对 `docs/api/*.en.md` / `*.zh.md`，剥掉 C 注释后逐块比代码。
**漂移 1**：zh `aead_chacha20.zh.md:107` 写 `aeada_chacha20_ctx`（多一个 `a`），
真实类型 `aead_chacha20_ctx`（`include/aead/aead_chacha20.h:50`）。已修。
**漂移 2**：en `aead_tls_handshake.en.md` 内联 4 个里程碑，头文件
`include/aead/aead_tls_handshake.h:91-98` 现有 7 个（缺 `C_HS 0x10`/`S_HS 0x20`/
`C_AP 0x40`/`S_AP 0x80`）；zh 刻意不内联（"见头文件"），故 zh 不过期、**en 过期**。
已补齐，与头文件逐字节一致。
**其余 11 处差异**：全部为合法翻译（注释翻译/中文标点/整块刻意省略），
门禁以白名单接受（当前仅 `aead_tls_handshake` 块 1）。
**门禁**：`scripts/check-doc-pair-consistency.py` →
`RESULT: PASS -- 34 en/zh pairs have identical code blocks`。
**自测**：真树 rc=0；植入拼写漂移 rc=1 且点名；仅注释差异 rc=0。
**变异 2/2 KILLED**：A（不剥注释）→ 自测报 `real tree must pass`；
B（忽略白名单）→ 门禁 rc=1。
**符号存在性核对**：初版 678 假阳性（漏缩进 `#define`/枚举成员），
修正后仍 20 个，逐一核查**全部误报**（环境变量 `AEAD_PQ_BACKEND`、
内部符号 `aead_ghash_soft`、结构体 `aead_siv_key`、头文件名 `aead_kdf`）
→ **不做自动门禁**。
报告 `build/SP248-DOC-PAIR-CONSISTENCY.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

