import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-513 翻译文档的"刻意省略"与"过期内联"是两种相反的漂移，必须分别处置
[症状] 34 对 en/zh 文档对比：zh 把状态枚举留给头文件（"见头文件"），
     en 内联了同一枚举——头文件后来加了 4 个里程碑常量，**en 过期、zh 不过期**。
     另一处 zh 把 `aead_chacha20_ctx` 拼成 `aeada_chacha20_ctx`。
[根因] ① "内联 vs 引用头文件"是两种维护策略：内联者随头文件演化而过期，
     引用者永远新鲜；② 拼写错误在翻译过程中引入，en/zh 无交叉校验。
[判据] ① 翻译对之间"整块省略"是**合法**的，门禁必须白名单化并注明理由；
     ② "内联代码块"是**高风险**的，必须与头文件对照（本轮漂移 2 靠人工发现）；
     ③ 类型名/函数名拼写应做 en/zh 交叉校验（本轮漂移 1 靠代码块对比发现）；
     ④ 判据：门禁剥掉注释后比代码，注释差异不算漂移。
[实测] 两处漂移修正后门禁 PASS（34 对）；变异 2/2 KILLED。
[同族] D-509（glob 盲区）、D-511（嵌套 fixture）。

## D-514 符号存在性核对不适合做自动门禁：环境变量/内部符号/头文件名都是误报
[症状] 尝试"文档引用的 `AEAD_*`/`aead_*` 是否存在于 `include/aead/`"的自动核对，
     初版 678 个假阳性（漏缩进 `#define` 与枚举成员），修正后仍 20 个，
     逐一核查**全部为误报**：环境变量（`AEAD_PQ_BACKEND` 由 tests 的 setenv 读取）、
     内部符号（`aead_ghash_soft` 在 src/）、结构体名（`aead_siv_key`）、
     头文件名（`aead_kdf` 指 `aead_kdf.h`）。
[根因] "符号存在性"无法用单一正则判定——同名标识符可能属于不同命名空间
     （宏/函数/结构体/环境变量/文件名），且公共头文件不是唯一来源。
[判据] ① 不要为"看起来能自动化"的核对写门禁——先做**假阳性抽样**，
     若假阳性率高于真阳性，该核对只能作为人工审查的线索清单；
     ② 判据：门禁的每条规则上线前，必须用真实数据跑一遍并人工核对全部命中；
     ③ 本轮结论：符号核对保留为**线索**，不进门禁。
[实测] 678 → 20 → 0 真阳性（全部误报）。
[同族] D-513（翻译漂移）、D-509（glob 盲区）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **In a translated doc pair, 'inline the code' and 'defer to the header' are two "
    "maintenance strategies with opposite drift directions.** The zh doc deferred the TLS "
    "handshake state enum to the header; the en doc inlined it. When the header gained four "
    "milestone constants, **en went stale and zh stayed fresh**. A gate that compares only "
    "code (comments stripped) accepts deliberate omissions via a whitelist, but inlined code "
    "must additionally be checked against the header — that check found the drift only "
    "because a human read it (SP248, D-513).\n"
    "- **Do not ship an existence-check gate before sampling its false positives.** A "
    "\"does this `AEAD_*`/`aead_*` symbol exist in `include/aead/`?\" check produced 678 "
    "hits, then 20 after fixing the extractor — and **all 20 were false positives**: "
    "environment variables read by tests (`AEAD_PQ_BACKEND`), internal symbols (`aead_ghash_soft` "
    "in src/), struct names (`aead_siv_key`), and header filenames (`aead_kdf`). The same "
    "identifier can live in several namespaces and the public headers are not the only source. "
    "If the false-positive rate exceeds the true-positive rate, keep the check as a manual "
    "lead list, not a gate (SP248, D-514).\n"
)
marker = "- **A selftest assertion must match the gate's actual output field.**"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

