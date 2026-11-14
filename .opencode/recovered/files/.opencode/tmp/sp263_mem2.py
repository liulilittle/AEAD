import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-543 枚举成员是集合——顺序不敏感，但显式/隐式值必须等价解析
[症状] 文档内联枚举若按**顺序**比对会误报（文档常换序排版）；
     若只比成员名、不比值，则会漏掉 `AEAD_DEMO_B = 2`（头文件 `= 1`）这类漂移。
[根因] 把枚举当成"有序列表"而非"名字→值的映射"。
[判据] ① 枚举成员比对必须**顺序不敏感**（集合语义）；
     ② 必须做**显式/隐式值等价解析**——`AEAD_DEMO_A` 隐式为 0，
     与头文件 `= 0` 等价；`AEAD_DEMO_B, AEAD_DEMO_C = 5` 要顺序解析隐式值；
     ③ 判据：值解析后按名字比对，禁止按位置比对。
[实测] 3 个文档枚举全部一致；换序与隐式值两用例均 PASS。
[同族] D-538（签名比对参数名是噪声）、D-539（数组衰减顺序）。

## D-544 门禁崩溃不是失败——自测必须断言"报告行存在"而非只看 rc
[症状] 变异禁用名字存在性检查后，门禁在 `hdr[name]` 上抛 KeyError 崩溃，
     自测 rc≠0——**看起来被 KILLED，实为崩溃冒充击杀**（与 D-542 同族）。
[根因] 自测只断言 rc≠0，不区分"断言失败"与"崩溃"。
[判据] ① 自测必须断言**期望的诊断行存在**（计数行/点名行）；
     ② 提供 `assert_reported(out)` 守卫，崩溃时给出
     "gate crashed instead of reporting" 的明确断言失败；
     ③ 判据：变异后先看输出里有没有期望的诊断行。
[实测] 加守卫后变异 C 以正确断言失败被 KILLED。
[同族] D-542（崩溃冒充击杀）、D-541（夹具滞后）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **Enum members are a set, not a list — compare order-insensitively, "
    "but resolve implicit values before comparing.** A doc may reorder "
    "members for layout, so positional comparison produces false drift; "
    "comparing only names misses `AEAD_DEMO_B = 2` against a header `= 1`. "
    "Parse each member to its integer value (implicit values continue from "
    "the previous one: `A, B, C = 5` gives A=0, B=1, C=5) and compare "
    "name→value maps (SP263, D-543).\n"
    "- **A gate crash is not a test failure — assert the diagnostic lines "
    "exist, not just rc!=0.** Disabling the name-existence check made the "
    "gate raise KeyError on `hdr[name]`; the selftest's rc!=0 looked like a "
    "kill. An `assert_reported(out)` guard that requires the count lines to "
    "be present turns the crash into a clear \"gate crashed instead of "
    "reporting\" assertion failure (SP263, D-544; same family as D-542).\n"
)
marker = "- **A gate must report its checked count"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

