import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-536 自我引用的扫描器必须排除自己——"记录"不是"使用"
[症状] `check-doc-macro-usage.py` 加白名单后自检报"10 个白名单宏**全部已被使用**"——
     因为 `all_text()` 扫描 `scripts/`，而脚本自身的 WHITELIST 里写着这 10 个宏名。
[根因] 扫描器把"记录该宏名的文件"当成"使用该宏的文件"。
[判据] ① 扫描"某标识符是否被使用"时，必须排除**扫描器自身**
     （`os.path.abspath(__file__)`）；② 更一般地，任何"记录/清单/白名单"
     都不算使用——若记录文件在扫描范围内，必须排除；③ 判据：自检报"全部已使用"
     与事实矛盾时，先怀疑扫描范围包含记录文件。
[实测] 排除自身后自检 PASS（10 个仍未使用）。
[同族] D-534（分组核对三处过度报告）、D-514（符号核对误报不做门禁）。

## D-537 白名单要带理由与自检——"永久豁免"会腐烂成"未经审查的堆积"
[症状] 10 个未使用公共宏若直接删除，可能砍掉有意的 API 面；
     若只做"报告"，则永远堆积无人处置。
[根因] 白名单只有"豁免"没有"到期条件"。
[判据] ① 白名单每条必须带**理由**（无理由即白名单自身缺陷）；
     ② 白名单必须**自检**：条目指向的宏**仍存在**且**仍未使用**——
     宏消失 → FAIL；获得调用者 → FAIL（说明它确实有用，应从白名单移除）；
     ③ 判据：白名单条目是"带到期条件的豁免"，不是"永久豁免"；
     ④ 报告措辞必须区分"全部有理由"与"有未记录的"，禁止用
     "all whitelisted" 掩盖未记录的条目。
[实测] 10 条全部带理由，自检 PASS；变异 2/2 KILLED。
[同族] D-535（未使用是报告不是失败）、D-536（自我引用）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    "- **A self-referential scanner must exclude itself — recording a name is not "
    "using it.** After adding a whitelist of ten unused macros, the usage report's "
    "self-check claimed all ten were \"now USED\" because the scan covered `scripts/` "
    "and the script's own WHITELIST spells out those names. When a scan for \"is "
    "this symbol used?\" covers a file that merely records the name, exclude that "
    "file (`os.path.abspath(__file__)`). If a self-check contradicts the facts, "
    "suspect the scan range first (SP260, D-536).\n"
    "- **A whitelist needs a reason per entry and a self-check — a permanent "
    "exemption rots into an unreviewed pile.** Deleting ten unused public macros "
    "outright risks cutting deliberate API surface; merely reporting them leaves "
    "the pile forever. Give each entry a reason (an entry without one is a defect "
    "in the list) and make the list self-checking: the macro must still exist and "
    "still be unused — if it disappears, fail; if it gains a caller, fail (it "
    "proved useful, drop it from the list). Word the report to distinguish \"all "
    "whitelisted with a reason\" from \"N without a recorded reason\" (SP260, D-537).\n"
)
marker = "- **A group-completeness check needs three scopes or it over-reports.**"
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

