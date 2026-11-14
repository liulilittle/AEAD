import io

# ---------- plan.md ----------
p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = ('- SP242：把"基准必须声明后端"从 §9 局部说明提升为 `docs/performance.md` §1.9 通用方法学条款'
        '（列头声明后端 + 复现命令可切换 + 跨分发器变更须注明版本或重测；点名"调公开入口且从不设 '
        '`AEAD_FORCE_BACKEND` 的基准无法满足"）；§7.2 补 digest 侧后端声明与 '
        '`AEAD_DIGEST_BACKEND=<tier>` 切换命令（已验证真实生效：SHA-256 auto 1.0521 vs soft 6.2588 cpb）；'
        '§5 digest 表补**实测**分发选择（MD5→md5-avx2、SHA-1/224/256→shani、SHA-384/512→avx2、'
        'SHA3/SHAKE→bmi、BLAKE2→soft）。**自我纠正**：最初按印象写成 SHA3→sha3_avx512、BLAKE2→blake2-avx2，'
        '与 `test_digest_dispatch` 实测不符，已更正。变异：把 §5 的 MD5 声明改为 `soft` → '
        '**KILLED**（与实测比对 CAUGHT），还原 sha256 逐字节一致；可证伪性前提已验证'
        '（数字确实随后端变化 5.9x）。build/SP242-BACKEND-DECLARATION-RULE.md。\n')
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

# ---------- process.md ----------
p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP242 — "基准必须声明后端"提升为通用规则
**新增 §1.9**：性能表必须在列头声明后端；复现命令必须可切换；跨分发器变更的
比较必须注明库版本或重测；点名"调公开 `*_encrypt_blocks` 入口且从不设
`AEAD_FORCE_BACKEND` 的基准无法满足该要求"。与 §1.6（setup 在计时区外）互补：
前者管"两侧操作对称"，后者管"测的是哪条路径"——二者是 SP241 失真的两个独立成因。
**§7.2 补 digest 侧**：`bench_digest` 同样不声明后端；补 `auto=0` tier 说明
（x86 的 avx512/blake2-avx2/md5-avx2、ppc64le 的 ppc-sha）与
`AEAD_DIGEST_BACKEND=<tier>` 切换命令。已验证开关真实生效：SHA-256
auto=1.0521 vs soft=6.2588 cpb（5.9x）。
**§5 digest 表补实测分发选择**（取自 `test_digest_dispatch`，`AEAD_TEST_VERBOSE=1`）：
MD5→md5-avx2、SHA-1/224/256→shani、SHA-384/512→avx2、SHA3/SHAKE→bmi、BLAKE2→soft。
**自我纠正**：我最初按印象写成 SHA3→sha3_avx512、BLAKE2→blake2-avx2，与实测不符
（实测 SHA3/SHAKE→bmi、BLAKE2→soft），已更正——若不复核就留在文档里即为第三条
"文档声称与实际不符"。§3/§4 表格继承 §2 的 "Best backend = gfni" 声明，无需补充。
**变异**：把 §5 的 MD5 声明改为 `soft` → KILLED（与实测比对 CAUGHT）；
还原 sha256 逐字节一致；可证伪性前提已验证（数字随后端变化 5.9x）。
报告 `build/SP242-BACKEND-DECLARATION-RULE.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

