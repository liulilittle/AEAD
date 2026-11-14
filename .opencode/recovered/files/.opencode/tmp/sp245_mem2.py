import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-507 "完整记录"与"完整套件"不是一回事：文档化排除必须参与判定
[症状] 三棵交叉树恢复完整运行后，记录各比注册数少一条（100/101、99/100、102/103），
     PARTIAL 规则如实报出；少的那条都是 `pq_slhdsa`——套件**默认排除**它
     （SLH-DSA 签名约 1e9 周期，qemu-user 下跑不完）。门禁无法区分
     "被排除"与"被漏跑"。
[根因] 判定用计数（recorded < registered 即 PARTIAL），而"注册集合"包含
     套件按设计不跑的测试；计数差里混入了**合法的**缺口。
[判据] ① 判定必须**按名字比对**（注册名集合 − 记录名集合 = shortfall），
     而非计数相减——后者会让一份写错的排除清单凭空放宽判定；
     ② 排除必须有**文档化来源**（此处=套件写 `excluded-tests.txt`，含理由），
     且 shortfall 中每个名字都须在该清单内，否则仍是 PARTIAL
     （打印 `unexplained-missing=N`）；③ 无排除时删除清单文件，不残留过期声明。
[实测] 变异 2/2 KILLED：忽略清单 → rc=1 三树全 PARTIAL；
     清单写入一条**实际已跑**的测试 → rc=1（该名字不在 shortfall 里，不能成为借口）。
[同族] D-485（阈值以下未执行）、D-491（把环境不支持当断言失败）。

## D-508 用 `ctest -N` 清点注册数会覆盖该树的执行记录（第三次自伤）
[症状] SP245 用 `ctest -N` 清点三棵交叉树的注册数，每次都把 LastTest.log
     覆盖成空壳（0 条），随后 PARTIAL 规则正确报出。
[根因] D-479：任何 ctest 调用都覆盖 LastTest.log。清点注册数不属于"跑测试"，
     却用了会留痕的命令。
[判据] ① 清点注册数从 `CTestTestfile.cmake` 读（`add_test(...)` 行），
     不要用 `ctest -N`；② 必须用 `-N` 时（如取 `Total Tests:`），
     在备份窗口内进行并同时取走全部所需信息（名+数），
     禁止事后再补一次 `-N`；③ 判据：清点后跑一次覆盖门禁，
     报 PARTIAL 即说明清点方式破坏了记录。
[实测] 本次三棵交叉树各被清点一次即被清空，逐棵重跑交叉套件恢复
     （100/100、99/99、102/102 全 PASS）。
[同族] D-479（首次记录）、D-493/D-495（自伤复现）、D-502（ctest -V 行号前缀）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **\"Complete record\" and \"complete suite\" are different: a suite may deliberately exclude "
    "tests, and the coverage gate must not call that a partial run.** `qemu-cross-suite.sh` excludes "
    "`pq_slhdsa` (SLH-DSA signing is ~1e9 cycles and cannot finish under qemu-user), so three cross "
    "trees showed records one short of registered (100/101, 99/100, 102/103) and the PARTIAL rule "
    "fired on a designed gap. Fix: the suite writes `Testing/Temporary/excluded-tests.txt` (names + "
    "reason), and the gate compares **by name** — registered names minus recorded names = shortfall, "
    "and every shortfall name must appear in the exclusion list or the tree is still PARTIAL. Name "
    "comparison, not count subtraction: a count-based rule lets a wrong exclusion list silently "
    "widen the verdict (SP245, D-507).\n"
    "- **Never use `ctest -N` to enumerate a tree's tests — it rewrites `LastTest.log`. Read "
    "`CTestTestfile.cmake` instead.** Third self-inflicted hit: counting registered tests in three "
    "cross trees with `ctest -N` left each log as an empty `Start/End testing` wrapper (0 records), "
    "which the coverage gate correctly reported. If `-N` is unavoidable, do it inside a backup window "
    "and take everything needed in that one call (names AND count) — a second `-N` later clobbers the "
    "log again. Diagnostic: after any enumeration, run the coverage gate; a PARTIAL means the "
    "enumeration destroyed the record (SP245, D-508; cf. D-479, D-502).\n"
)
marker = "- **Every ctest invocation overwrites"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

