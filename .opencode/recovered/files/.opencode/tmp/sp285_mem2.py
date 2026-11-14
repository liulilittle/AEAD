import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-597 DECL 的 \s+ 漏检 * 紧邻函数名（check-doc-signatures.py）
[症状] `DECL` 的 `ret` 组与 `name` 组间是 `\\s+`（要求空格），但
     `AEAD_API const char *aead_foo(...)` 中 `*` 与 `aead_foo` 间**无空格**
     → **20 个声明漏检**（`aead_extra_name`/`aead_status_str` 等）。
[根因] 正则假设返回类型与函数名间总有空格，但 `*name` 形式无空格。
[判据] ① 新增 `DECL_STAR`（`ret` 以 `*` 结尾 + ` *` 分隔）与 `DECL` 并用；
     ② 判据：`AEAD_API const char *aead_foo(...)` 必须被匹配。
[实测] 修法后 20 个漏检 → 0；真树 `semantic signature mismatches: 0`。
[同族] D-589（AEAD_ALIGN 字段漏检）、D-583（MEMBERISH 正则漏短名）。

## D-598 用 \s* 替代 \s+ 会过度匹配（SP285 自测缺陷）
[症状] 初版直接把 `DECL` 的 `\\s+` 改为 `\\s*` → `ret` 组**吞掉** `aead_gcm`
     → 文档散文 `seal`/`open` 被误报为幽灵函数（4 个误报）。
[根因] `\\s*` 让 `ret` 组与 `name` 组间**零空格**也可匹配，`ret` 非贪婪
     但被 `name` 的 `[a-z_]` 约束——`aead_gcm_seal` 中 `ret` 吞掉 `aead_gcm`。
[判据] ① 修正必须**限定** `ret` 以 `*` 结尾（`DECL_STAR`），而非放宽 `\\s+`；
     ② 判据：文档散文不得被误报为幽灵函数。
[实测] 改用 `DECL_STAR` 后真树 0 误报。
[同族] D-581（DECL 过度触发）、D-595（31 个误报）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A `\\s+` between return type and function name misses every '
    '"const char *name(...)" declaration.** 20 public APIs with a pointer '
    'return and no space before the name were invisible to '
    '`check-doc-signatures.py`. Add a second pattern that requires the '
    'return type to end in `*` (SP285, D-597).\n'
    '- **Relaxing `\\s+` to `\\s*` over-matches: the return-type group then '
    'swallows the function name prefix.** Fixing the pointer-return blind '
    'spot by widening the separator made `aead_gcm_seal` parse as return '
    '`aead_gcm` + name `seal`, reporting prose as ghost functions. Restrict '
    'the fix to the actual shape (`ret` ends with `*`) instead of widening '
    'the separator (SP285, D-598).\n'
)
marker = '- **Multi-line declaration support needs a `decl_lines` set'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

