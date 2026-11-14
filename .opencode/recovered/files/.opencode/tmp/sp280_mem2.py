import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-585 白名单空 reason 静默接受（check-doc-macro-usage.py）
[症状] `WHITELIST` 只验证"存在且未使用"，**不验证 reason 非空** →
     空 reason 被静默接受（与 D-582 同族）。
[根因] reason 是白名单的全部意义，但门禁从不读它。
[判据] ① `WHITELIST` 每个条目必须有**非空** reason；② 空 → FAIL；
     ③ 判据：空 reason 夹具必须 FAIL 并点名宏。
[实测] 修法后真树 + 空 reason → `FAIL whitelist: AEAD_TLS_HRR_RANDOM_BYTES
      has an empty reason`；真树仍 PASS。
[同族] D-582（whitelist 未验证）、D-573（静默接受）。

## D-586 自测夹具复制 scripts/ 导致 all_text 自污染
[症状] SP280 自测初版夹具复制 `scripts/` → `all_text()` 扫到
     `check-doc-macro-usage.py`（含全部宏名）→ 9 个白名单宏报"now USED"，
     掩盖了目标检测（空 reason）。
[根因] 夹具复制了被测脚本自身，而门禁的 `all_text()` 会扫 `scripts/`。
[判据] ① 夹具**禁止**复制 `scripts/`（除非门禁明确排除）；
     ② 判据：夹具的 FAIL 计数必须**只**来自目标检测（如 `1 whitelist problem`）。
[实测] 改为不复制 `scripts/` 后 `FAIL -- 1 whitelist problem(s)`。
[同族] D-584（文件名当内容 sed）。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **A whitelist entry without a reason is a silent exemption: FAIL it.** '
    '`check-doc-macro-usage.py` verified that each whitelisted macro exists '
    'and is unused, but never read the reason field, so an empty string '
    'passed. Check `reason.strip()` is non-empty (SP280, D-585).\n'
    '- **A selftest fixture that copies `scripts/` self-pollutes a gate whose '
    '`all_text()` scans `scripts/`.** Copying the tree for '
    '`check-doc-macro-usage.py` made its own macro names look like uses, so 9 '
    'whitelisted macros reported "now USED" and masked the empty-reason '
    'detection. Do not copy `scripts/` into such a fixture; the tell is a FAIL '
    'count far larger than the target detection (SP280, D-586).\n'
)
marker = '- **A whitelist that is only read, never verified'
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

