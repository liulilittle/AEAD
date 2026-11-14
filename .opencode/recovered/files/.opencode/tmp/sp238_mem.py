import io

p = '.opencode/plan.md'
s = io.open(p, encoding='utf-8', newline='').read()
line = ('- SP238：`tests/` 执行覆盖清点——扫 30 棵 `build*` 树、108 个 ELF 测试二进制、'
        '124 个注册 ctest 名，**注册测试从未执行数 = 0**（140 个测试名有执行记录）。'
        '3 个"从未被记录"的二进制均为**有意不注册**且本轮实跑通过：`test_aead_net`'
        '（ctest 名是 `net_echo`，需 `AEAD_BUILD_ASIO=ON`，asio 树 EXIT=0）、'
        '`test_easy`（bench 产物，333 checks 0 failures）、`test_pq_slhdsa_be`'
        '（s390x 大端替代探针，`qemu-s390x.expect` 明确 SKIP，原生 4/4 通过 4 s）。'
        '纠正两个口径陷阱：`build/` 只是文档目录必须扫 `build*`；二进制名 ≠ ctest 名'
        '（`net_echo`、`digest_gate_${_tier}` 变量引用）且必须用 ELF magic 过滤 `.c.o.d`。'
        'build/SP238-TEST-COVERAGE-SWEEP.md。\n')
if not s.endswith('\n'):
    s += '\n'
s += line
io.open(p, 'w', encoding='utf-8', newline='').write(s)
print('plan.md updated')

p2 = '.opencode/process.md'
s2 = io.open(p2, encoding='utf-8', newline='').read()
block = '''
## SP238 — tests/ 执行覆盖清点：124 个注册测试全部有执行证据
口径：扫 30 棵 `build*` 树，注册名取自 `tests/**/CTestTestfile.cmake`，二进制要求
ELF magic + 可执行，证据取自各树 `LastTest.log` 的 `N/M Test:` 行。
**结果：108 个 ELF 测试二进制、124 个注册 ctest 名、140 个有记录的测试名；
注册测试从未执行数 = 0。**
3 个"从未被记录"的二进制逐个核查后确认均为**有意不注册**，且本轮都实跑通过：
- `test_aead_net`：ctest 名是 `net_echo`（`tests/net/CMakeLists.txt:18`），
  需 `AEAD_BUILD_ASIO=ON`；在 `build/async-usability` 里已记录 5 次，本轮 EXIT=0。
- `test_easy`：`bench/CMakeLists.txt:45` 的 bench 产物；原生 333 checks、0 failures。
- `test_pq_slhdsa_be`：s390x 大端替代探针，`tests/qemu-s390x.expect:87` 明确 SKIP
  （qemu-s390x 下 keyGen-only 超 300 s，实测）；原生 x86-64 4/4 通过、4 s。
**两个口径陷阱（已纠正）**：① `build/` 只是文档目录，必须扫 `build*`——只扫 `build/`
会得出"sp4_* 从未执行"的错误结论（实际在 12 棵 SP4 树里全有记录）；
② 二进制名 ≠ ctest 名（`net_echo`；`digest_gate_${_tier}`/`digest_kat_${_ktier}`
是 CMake 变量引用，真实二进制是 `test_digest_kat`），且 `.c.o.d` 等副产物会被
`-name 'test_*'` 收进来，必须用 ELF magic 过滤（与 D-490 同一判据）。
报告 `build/SP238-TEST-COVERAGE-SWEEP.md`。
'''
if not s2.endswith('\n'):
    s2 += '\n'
s2 += block
io.open(p2, 'w', encoding='utf-8', newline='').write(s2)
print('process.md updated')

