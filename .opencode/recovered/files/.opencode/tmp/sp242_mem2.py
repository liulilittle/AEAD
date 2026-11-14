import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-499 文档规则要能从实测证伪，否则只是装饰性声明
[症状] SP242 给 `docs/performance.md` 加 §1.9"基准必须声明后端"后，我按印象
     写出 §5 digest 表的后端列表（SHA3→sha3_avx512、BLAKE2→blake2-avx2），
     与 `test_digest_dispatch` 实测不符（实测 SHA3/SHAKE→bmi、BLAKE2→soft）。
[根因] 规则本身是对的，但"照印象填事实"会让规则的第一个应用就是错的；
     且若只写规则而不给可执行的核对方法，规则无法被证伪。
[判据] ① 文档中凡填入"实测值/实测选择"的，必须当场运行取证
     （此处 `AEAD_TEST_VERBOSE=1 test_digest_dispatch`），禁止凭印象；
     ② 新增的每一条规则都要配一个**可执行的核对**（此处=文档声明 vs
     dispatch 输出逐条比对），并能以变异杀死（把 MD5 声明改 soft → CAUGHT）；
     ③ 规则要声明其可证伪性前提（此处=数字确实随后端变化，实测 5.9x）。
[实测] 变异 KILLED；还原 sha256 逐字节一致；SHA-256 auto 1.0521 vs soft 6.2588。
[同族] D-496（取证口径错误致误报）、D-497（基准不命名后端）。

## D-500 同一缺陷会同时污染"方法学说明"与"受它约束的表格"
[症状] SP241 把"基准不命名后端"写进 §9 后，`bench_digest`（§7.2）与 §5 digest 表
     仍未声明后端——规则写在局部，受其约束的其他位置照旧违规。
[根因] 把规则写在"发现它的地方"而不是"管辖它的地方"，且未回头扫描同类表格。
[判据] ① 通用规则必须写入方法学节（§1），不能只写在个案小节里；
     ② 写入后必须**反向扫描**所有受约束对象：本例=所有含 "ours" 列的表格
     （§3/§4 继承 §2 环境表的 "Best backend"；§5 需单列；§7.2 需补切换命令）；
     ③ 每个对象要么补声明，要么显式说明它继承了哪一条。
[实测] §5 已补实测选择；§7.2 已补 `AEAD_DIGEST_BACKEND` 切换；§3/§4 确认继承 §2。
[同族] D-495（判定行与 exit status 不一致）、D-494（失败分支不可达）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **A rule added to a document must come with an executable check, or it is decoration "
    "— and its first application is where you will get the facts wrong.** Adding "
    "\"name the backend you measured\" to `docs/performance.md` §1.9, I filled in section 5's "
    "digest table from memory (SHA3→`sha3_avx512`, BLAKE2→`blake2-avx2`); "
    "`AEAD_TEST_VERBOSE=1 test_digest_dispatch` shows SHA3/SHAKE→`bmi` and BLAKE2→`soft`. "
    "Rules: never transcribe a measured value from recollection — run the probe at the moment "
    "of writing; attach a check that compares the doc against the measured output; and prove "
    "the rule is load-bearing by mutating one entry (MD5→`soft`) and seeing the check catch "
    "it, plus confirming the numbers actually move with the backend (SHA-256 auto 1.0521 vs "
    "soft 6.2588 cpb) (SP242, D-499).\n"
    "- **Write a general rule in the methodology section, not in the subsection where you found "
    "the problem — then scan backwards for every object it governs.** Recording \"benchmarks "
    "must name their backend\" inside section 9 left `bench_digest` (§7.2) and the §5 digest "
    "table non-compliant. After promoting it to §1.9, the sweep found: §3/§4 inherit §2's "
    "\"Best backend = gfni\" line, §5 needed its own measured list, §7.2 needed the "
    "`AEAD_DIGEST_BACKEND=<tier>` switch. Each governed object must either carry the "
    "declaration or name the clause it inherits (SP242, D-500).\n"
)
marker = "- **Every ctest invocation overwrites"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

