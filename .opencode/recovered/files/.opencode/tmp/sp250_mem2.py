import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-517 一行式正则漏掉 case 分支字面量，把"脚本接受"误判成"文档漂移"
[症状] 文档写 `bash scripts/build-wsl.sh release native`，探针用
     `^\\s*(release|debug|native|aarch64)\\b` 扫描脚本，只找到 `debug`/`native`，
     初判"文档写了脚本不接受的 release"。实际 `case` 分支 `debug|release)`
     **接受 release**，`--help` 用法行也写明 `[debug|release]`。
[根因] 正则只匹配**行首独立单词**，而 `case` 分支把多个字面量写在
     同一行（`debug|release)`），且带 `|` 分隔符。
[判据] ① 探测"脚本接受哪些参数"必须**实跑 `--help`** 或解析 `case` 语句
     的**全部**分支，不能用行首单词正则；② 判据：任何"文档与实现不一致"
     的结论，必须先用**最小复现实跑**（此处 `--help`）确认，再下结论；
     ③ 探针自身的缺陷要先排除（本轮探针缺陷，非文档缺陷）。
[实测] `bash scripts/build-wsl.sh --help` rc=0，用法行含 `[debug|release]`。
[同族] D-515（白名单键失配）、D-514（符号核对误报）。

## D-518 文档命令门禁的三类对象：脚本存在、目录存在、目标可解析
[症状] 文档中的构建/测试命令若指向不存在的脚本/目录/目标，读者按文档操作
     会直接失败，但没有任何门禁检查这一点。
[根因] 文档命令是**手写**的，与脚本/CMake 目标无自动关联。
[判据] ① 文档命令门禁的最小集 = **脚本存在性 + 目录存在性 + 目标可解析**；
     ② 剥掉**整行注释**（注释掉的命令不是文档指令，否则假阳性）；
     ③ 目标存在性对照**某一棵已配置树**的 `build.ninja` 输出，
     并在门禁注释里写明"只对照这一棵"（跨树目标会误报）；
     ④ 判据：门禁上线前用真实文档跑一遍，确认 0 假阳性。
[实测] 4 脚本 + 1 目录 + 16 目标全部 PASS；变异 2/2 KILLED。
[同族] D-513（翻译漂移）、D-515（键失配）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **Never conclude 'the docs drifted from the implementation' from a regex that "
    "only matches line-leading words.** A probe scanning for `release|debug|native` "
    "found only `debug`/`native` in `build-wsl.sh` because the `case` branch writes "
    "`debug|release)` on one line — so the docs' `build-wsl.sh release native` looked "
    "invalid. Running `bash scripts/build-wsl.sh --help` showed `[debug|release]` is "
    "accepted. Before reporting a doc/impl mismatch, reproduce it minimally (SP250, "
    "D-517).\n"
    "- **A documentation-command gate needs exactly three existence checks: script, "
    "directory, target.** Strip whole-line comments first (a commented-out command is "
    "not an instruction, and treating it as one yields false positives). Resolve targets "
    "against one named configured tree's `build.ninja` and say so in the gate's comment — "
    "targets that exist only in a cross tree would otherwise be misreported. Run the gate "
    "on the real docs before shipping it to confirm zero false positives (SP250, D-518).\n"
)
marker = "- **When extending a gate's coverage, re-derive every whitelist key.**"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

