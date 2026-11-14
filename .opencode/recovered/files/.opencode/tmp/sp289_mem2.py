import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-605 resolve() 拒绝负值致 TypeError 崩溃（check-doc-enums.py）
[症状] `resolve()` 的 `^(\\d+)$` 拒绝负值 → `aead_status`（19 个负值成员）
     返回 `None` → 门禁存储 `hdr['aead_status'] = None`；若文档内联 →
     `set(None)` 抛 **TypeError 崩溃**。当前无害（无文档内联）。
[根因] 枚举值解析只接受非负十进制；C 枚举允许负值。
[判据] ① 值解析须接受 `-?\\d+`；
     ② 判据：`resolve()` 对 `aead_status` 不得返回 `None`。
[实测] 修正后 `resolve()` 返回 `None` 的枚举 1 → 0。
[同族] D-601（MEMBER 正则漏检同行多成员）、D-603（`\\s*` 跨行致行号错误）。

## D-606 探针复制门禁函数致误判（SP289 排查陷阱，D-604 同族）
[症状] 排查 SP289 时，探针 `sp289_enum3.py` 复制了**旧 `resolve()`**
     → 报告 `aead_status` 仍不可解析，实为探针陈旧（门禁已修）。
[根因] 探针复制门禁函数后未同步更新（与 D-604 同族）。
[判据] ① 探针必须**从门禁模块导入函数**，禁止复制；
     ② 判据：探针结论须与门禁实跑一致。
[实测] 从门禁导入 `resolve` 后 0 个枚举不可解析。
[同族] D-604（探针用未更新的独立正则）、D-484（变异锚点陈旧）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **An enum value parser that accepts only `^\\d+$` silently turns a '
    'negative-valued enum into `None` in the header map.** When a doc later '
    'inlines that enum, `set(None)` raises TypeError and the gate crashes '
    'instead of reporting. Accept `-?\\d+` (SP289, D-605).\n'
    '- **Never copy a gate function into a probe -- import it.** The SP289 '
    'probe carried its own copy of the old `resolve()`, so after the fix it '
    'still reported `aead_status` as unparseable. Same failure mode as the '
    'stale-regex probe (D-604) and the stale mutation anchor (D-484): a '
    'probe that duplicates gate logic diverges silently (SP289, D-606).\n'
)
marker = '- **A `\\s*` after a prefix group can cross the newline'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

