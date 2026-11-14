import io

p = '.opencode/discover.md'
s = io.open(p, encoding='utf-8', newline='').read()
block = '''
## D-657 KAT 覆盖门禁与 AEAD 测试覆盖审查
[排查] 8 个 AEAD 模式测试的边界覆盖；`check_kat_coverage.sh` rc=1。
[结论] AEAD 测试覆盖完整（null/invalid/tamper/tag/boundary/max/reject）。
      `check_kat_coverage.sh` rc=1 为**误报**——`kat_camellia.h` 由
      `test_camellia.c:57-62` 独立遍历（`KAT_CAMELLIA_COUNT`），非
      `verify_kats` 目标；且该脚本为**孤儿门禁**（未接入 `scripts/` 或
      `build-all.sh`）。
[判据] KAT 覆盖须区分 verify_kats 目标与独立测试；门禁须接入门禁集。
[实测] camellia KAT 由 test_camellia.c 遍历；check_kat_coverage 未接入。
'''
if not s.endswith('\n'):
    s += '\n'
s += block
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('discover.md updated')

p2 = '.opencode/memory.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
bullets = (
    '- **`check_kat_coverage.sh` rc=1 is a false positive: `kat_camellia.h` '
    'is iterated by `test_camellia.c:57-62`, not by `verify_kats.c`; and the '
    'script is an orphaned gate (not wired into `scripts/` or `build-all.sh`).** '
    'Before fixing a gate, check whether it is connected to the gate set at '
    'all (SP330, D-657).\n'
)
marker = '- **Async examples: `async_file_encrypt` seal/open round-trips; the echo '
i = s2.index(marker)
j = s2.find("\n- **", i + 1)
s2 = s2[:j] + "\n" + bullets + s2[j + 1:]
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('memory.md updated')

