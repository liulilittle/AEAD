import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-519 变异存活先判断"变异是否真的改变行为"——冗余路径会让变异无效
[症状] 变异 A（值标志不消费下一 token）在自测下 **SURVIVED**。
     排查发现门禁有**第二条**分支（`elif a.startswith('--') ... i += 2`）
     同样消费 token，变异是冗余的，改哪一条都不影响行为。
[根因] 同一语义有两条实现路径；变异只改其中一条，另一条兜底。
[判据] ① 变异存活时，**先证明变异真的改变了行为**——若存在兜底路径，
     变异无效，必须**删除冗余**或**强化断言**；② 强化断言要选"只有目标路径
     才能满足"的输入（此处 `--mode fast`：`fast` 不是合法字面量，
     值标志不消费就必须报错）；③ 判据：变异 + 自测必须形成**唯一**失效路径。
[实测] 删除冗余分支 + `--mode fast` 夹具后变异 **KILLED**（`real tree must pass`）。
[同族] D-515（白名单键失配）、D-517（探针缺陷）。

## D-520 文档参数门禁的三个探针陷阱：行首锚、跨行、值标志
[症状] ① `case "$1" in(.*?)\\nesac` 要求 `esac` 在行首，实际有缩进 → 全 SKIP；
     ② 调用参数正则用 `\\s` 匹配换行，把下一行 `ctest ...` 当成脚本参数 → 4 假阳性；
     ③ `--compiler clang` 的 `clang` 被当独立参数 → 假阳性。
[根因] 正则的**边界**与**作用域**与真实文本不符。
[判据] ① 解析 `case` 语句不能假设 `esac` 行首——用 `case\\s+"\\$1"\\s+in(.*?)esac`；
     ② 提取**同一行**的参数必须用 `[ \\t]+`，禁止 `\\s`（含换行）；
     ③ 值标志（派发器分支 `shift` 且读 `${1`）的下一 token 是**值**，
     必须从参数序列中移除；④ 判据：门禁上线前用真实文档跑一遍，
     确认假阳性为 0（本轮 3 个缺陷全部在真实树上暴露）。
[实测] 三处修正后真实树 PASS（8 参数），自测夹具含 `--mode fast`。
[同族] D-518（文档命令门禁）、D-517（探针缺陷）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **When a mutant survives, first prove the mutation actually changes behavior.** "
    "A mutant that stopped value flags from consuming the next token survived because a "
    "second branch in the gate also advanced by two — the mutation was redundant with an "
    "existing path. Delete the redundant branch so the value-flag logic is the single "
    "authority, and strengthen the selftest with an input only the target path can satisfy "
    "(`--mode fast`, where `fast` is not a valid literal). A mutant and its selftest must "
    "form the **only** failure path (SP251, D-519).\n"
    "- **Three regex traps in a doc-argument gate: line-start anchors, newline-spanning "
    "`\\s`, and value flags.** `case \"$1\" in(.*?)\\nesac` silently skipped every script "
    "because `esac` was indented — use `case\\s+\"\\$1\"\\s+in(.*?)esac`. Extracting "
    "same-line arguments with `\\s` swallowed the next line's `ctest ...` as a script "
    "argument — use `[ \\t]+`. And a value flag's next token (`--compiler clang`'s `clang`) "
    "must be removed from the argument sequence, or it is reported as rejected. Run the gate "
    "on the real docs before shipping; all three defects surfaced there (SP251, D-520).\n"
)
marker = "- **Never conclude 'the docs drifted from the implementation' from a regex that"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

