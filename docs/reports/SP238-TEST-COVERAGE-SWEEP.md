# SP238 — `tests/` 执行覆盖清点：124 个注册测试全部有执行证据

## 目标

SP237 把**构建树**的执行覆盖清空到 `0 gap / 0 partial`。本轮把同一清点应用到
**测试层**：注册的每个 ctest 测试、构建出的每个测试二进制，是否都真的被执行过。

## 清点口径

- **树**：仓库根下 30 个 `build*` 目录（含 `build`、`build-deliver*`、`build-*`）。
- **注册测试**：所有树 `tests/**/CTestTestfile.cmake` 里的 `add_test(...)` 名。
- **测试二进制**：树内 ELF 可执行文件（`\x7fELF` + `X_OK`），排除 `CMakeFiles/`。
- **执行证据**：树内 `Testing/Temporary/LastTest.log` 的 `N/M Test: <name>` 行。

## 结果

| 项 | 数量 |
|---|---|
| 树 | 30 |
| ELF 测试二进制 | 108 |
| 注册的 ctest 名 | 124 |
| 有执行记录的测试名 | 140 |
| **注册测试从未执行** | **0** |

**124 个注册测试全部有执行证据。**

## 三个"从未被记录"的二进制——均为**有意不注册**

清点初版列出 3 个二进制在任何 LastTest.log 里都找不到记录，逐个核查后确认
全部是设计如此，且本轮都实际跑过：

| 二进制 | 为何不注册 | 本轮实跑 |
|---|---|---|
| `test_aead_net` | 需 `AEAD_BUILD_ASIO=ON`（`CMakeLists.txt:198`）；注册名是 **`net_echo`**（`tests/net/CMakeLists.txt:18`），在 asio 树里已记录 5 次 | `build/async-usability` 中 `ctest -R net_echo` **EXIT=0** |
| `test_easy` | `bench/CMakeLists.txt:45` 的 bench 产物，非 ctest 测试 | 原生 **EXIT=0，`test_easy: 333 checks, 0 failures`** |
| `test_pq_slhdsa_be` | s390x 大端替代探针；`tests/qemu-s390x.expect:87` 明确 **SKIP**（qemu-s390x 下 keyGen-only 就超 300 s，实测），字节序由 ML-KEM/ML-DSA/SHA-3 KAT 覆盖 | 原生 x86-64 **EXIT=0，4/4 通过，4 s** |

## 两个易踩的口径陷阱（本轮纠正）

1. **`build/` 只是文档目录**，真正的构建树是 `build*`（30 棵）。第一版只扫 `build/`
   得出"16 棵 PARTIAL、`sp4_*` 从未执行"的**错误结论**；改成扫 `build*` 后
   `sp4_kat`/`sp4_decrypt`/`sp4_decrypt_gate_off` 在 12 棵 SP4 树里全部有记录。
2. **二进制名 ≠ ctest 名**：`test_aead_net` 的 ctest 名是 `net_echo`；
   `digest_gate_${_tier}`/`digest_kat_${_ktier}` 是 CMake 变量引用（后缀来自循环），
   `test_digest_kat` 才是真实二进制名。按名匹配会把这些误判为缺口。
   另外 `.c.o.d` 这类构建副产物会被 `-name 'test_*'` 收进来，必须用 ELF magic 过滤
   （与 D-490 的矩阵发现逻辑同一判据）。

## 未验证

- 只验证"有执行记录"，未逐格核对每个测试在**每棵适用树**里都跑过（树覆盖门禁管的是
  整棵树是否完整执行，本轮管的是测试名是否至少被某棵树执行过）。
- `test_pq_slhdsa_be` 只在原生 x86-64 验证；其设计目标平台 s390x 上按 expect 文件 SKIP
  （理由是该模拟器下跑不完，已由 `tests/qemu-s390x.expect` 记录）。
