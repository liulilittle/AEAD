import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-591 DECL 单行匹配漏检 386 个多行声明（check-doc-api-comments.py）
[症状] `DECL` 用 `re.match`（行首）+ `[^;{]*`（单行内）→ **只匹配 160 个
     单行声明**，**386 个多行声明从未被检查**（与单行名完全不重叠）。
     探针：`sp283_names.py` 确认 386 个多行名与 160 个单行名**零重叠**。
[根因] `re.match` 只匹配行首，多行声明的首行不含 `;` → 不匹配。
[判据] ① `DECL` 必须跨行匹配（`re.M` + `finditer(text)`）；
     ② 家族链回退必须用 `finditer` 的 `start`/`end` 精确定位（不能用
     `DECL.match(lines[j])`——多行声明的续行不匹配会断链）；
     ③ 判据：`decl_total` 必须包含全部 `AEAD_API` 声明（160 → 543）。
[实测] 修法后 `decl_total: 543`，但家族链回退逻辑需重设计（见 D-592）。
[同族] D-589（AEAD_ALIGN 字段漏检）、D-581（DECL 过度触发）。

## D-592 家族链回退逻辑处理多行声明续行时断链（SP283 修复尝试）
[症状] 改用 `DECL.finditer(text)` 后，`no header comment` 从 29 → 134~415
     （视回退逻辑而定）——多行声明的续行被 `DECL.match(lines[j])` 判定为
     "非声明" → 家族链断裂 → 同一注释块覆盖的连续声明被误报为未覆盖。
[根因] 家族链回退用 `DECL.match(lines[j])`（单行匹配）判断"前一行是否声明"，
     但多行声明的续行不含 `AEAD_API` → 不匹配 → 断链。
[判据] ① 家族链回退必须用 `finditer` 的 `start`/`end` 精确定位前一个
     声明的首行/末行；② 续行必须被**跳过**（不参与家族链判定）；
     ③ 判据：同一注释块覆盖的连续多行声明必须被识别为同族。
[实测] 多次尝试（`prev_end - 1`、`prev_start - 1`、`consecutive` 判定）
     均产生 134~415 误报 → **回退**，下轮专项重设计。
[同族] D-588（无 DEFERRED 时不对称检查跳过）。

## D-593 31 个真实未文档化 API（SP283 修复暴露）
[症状] 多行声明检查暴露 **31 个真实未文档化 API**（`in_docs=False`）：
     `aead_eax_stream_init`、`aead_ocb_stream_init`、`aead_dsa_priv_from_pem`、
     `aead_hmac`、`aead_ssl3_master_secret` 等——无头文件注释且无文档。
[根因] 门禁从未检查多行声明的注释覆盖（D-591）→ 缺陷长期隐藏。
[判据] ① 31 个 API 必须补头文件注释 + 文档；② 补后门禁（多行版本）必须
     `undocumented: 0`；③ 判据：`in_docs=False` 计数必须为 0。
[实测] 本轮**未修**（需系统性补文档）→ 记为下轮专项任务。
[同族] D-591（漏检根因）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A declaration regex applied with `re.match` per line sees only '
    'single-line declarations: 386 of 548 `AEAD_API` declarations in this '
    'tree were never checked.** Use `finditer` over the whole text with '
    '`re.M` so wrapped parameter lists match (SP283, D-591).\n'
    '- **A family-chain walk that asks "is the previous line a declaration?" '
    'with a single-line regex breaks on wrapped declarations.** The '
    'continuation lines of a multi-line declaration are not declaration '
    'starts, so the chain stops and a whole documented family is reported '
    'uncovered. Locate the previous match with `finditer` start/end and skip '
    'its continuation lines explicitly (SP283, D-592).\n'
    '- **Fixing the multi-line blind spot exposed 31 genuinely undocumented '
    'APIs** (`aead_eax_stream_init`, `aead_dsa_priv_from_pem`, ...). A gate '
    'that has never looked at a code path hides real defects; when the fix '
    'requires both a redesign and 31 documentation patches, record the '
    'finding and schedule it rather than shipping a half-working gate '
    '(SP283, D-593).\n'
)
marker = '- **A field regex that requires the type at column 0'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

