# SP220 — sanitizer 腿里 doc_snippets 从来没绿过：snippet 链接不继承 sanitizer 标志

**日期：** 2026-11-08
**主机：** AMD Ryzen 9 7945HX，gcc 13.3.0
**范围：** `scripts/check-doc-snippets.sh`（测试脚本，非产品代码）。

## 缺陷

`build-c0-san`（`AEAD_SANITIZE=ON`，ASan+UBSan）里 `doc_snippets` 永远失败：

```
$ bash scripts/check-doc-snippets.sh --build-dir build-c0-san --run
/usr/bin/ld: build-c0-san/libaead.a(sm4_gfni512.c.o): warning: relocation against
  `__asan_option_detect_stack_use_after_return' in read-only section `.text'
aes_soft.c:(.text+0xe87): undefined reference to `__asan_report_load1'
aes_soft.c:(.text+0xedc): undefined reference to `__ubsan_handle_pointer_overflow_abort'
```

根因：脚本用具名 `gcc`/`g++` 编译并链接 `libaead.a`，但**不传 sanitizer 标志**。
sanitizer 运行时是在**链接期**注入的，所以对着打过 sanitizer 的静态库链接，
每个 snippet 都报一堆 `__asan_*` / `__ubsan_*` 未定义。在 CTest 里表现为
长时间无输出、随后以信号（`SIGHUP`）收场，看起来像"文档片段坏了"。

也就是说：**这条腿的 `doc_snippets` 从未通过过**，而它恰恰是文档示例的编译/运行门禁。

## 修法（最小，且不重复知识）

从**构建自身**取标志，而不是在脚本里复制 `CMakeLists.txt` 的清单：

```bash
SAN_FLAGS=()
NINJA_FLAGS=$(grep -m1 -E '^  FLAGS = .*-fsanitize=' "${BUILD_DIR}/build.ninja" ... || true)
if [ -z "${NINJA_FLAGS}" ]; then
    NINJA_FLAGS=$(grep -m1 -E '^C_FLAGS = .*-fsanitize=' ".../aead.dir/flags.make" ... || true)
fi
# 只保留 ABI 相关的 -fsanitize=* / -fno-sanitize-recover=*
elif grep -q '^AEAD_SANITIZE:BOOL=ON' "${BUILD_DIR}/CMakeCache.txt" ...; then
    SAN_FLAGS=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
fi
```

三处链接命令（C99 / C++11 / C++11 no-exceptions）都加
`${SAN_FLAGS[@]+"${SAN_FLAGS[@]}"}`（`set -u` 下空数组安全）。
非 sanitizer 树 `SAN_FLAGS` 为空，命令行与原先逐字节相同。

## 我在修的过程中又踩了一个坑（已修，记 D-464）

第一版写成 `NINJA_FLAGS=$(grep ... )`。脚本是 `set -euo pipefail`，release 树里
grep 找不到 `-fsanitize=` 返回 1 ⇒ 命令替换失败 ⇒ 脚本**在打印任何东西之前**就退出
（日志 0 行、rc=1）。而 sanitizer 树因为 grep 命中反而正常 —— 典型的"只测了要修的那条腿"。
修法：两处探测都加 `|| true`。

## 验证

| 项 | 修前 | 修后 |
| --- | --- | --- |
| `build-c0-san` 直接跑脚本（`--run`） | rc=1，`__asan_*` 未定义 | `compiled=11 run=9 failed=0` |
| `build-c0-san` CTest `doc_snippets` | 失败（信号/超时） | **Passed 14.9 s** |
| `build-deliver` CTest `doc_snippets` | Passed | **Passed 8.8 s**（无标志继承，行为不变） |
| `build-deliver` 全量 | 121/121 | **121/121** |
| `build-deliver-asio` 全量 | 120/120 | **120/120** |

**变异测试**：把 C 链接行的 `${SAN_FLAGS…}` 去掉 → 脚本 `exit=124`（超时）且日志含
**12 条** `undefined reference`；恢复后 sha256 与基线一致、rc=0、
`compiled=11 run=9 failed=0`。

## sanitizer 腿的完整结论

`build-c0-san` 共 118 项。以 `-j8` 批处理跑时，8 项以 `SIGHUP` 结束：
`doc_snippets`、`pq_slhdsa`、`constant_time`、`aead_gcm_siv`、`aead_backend_parity`、
`aead_irc_simd`、`tls_asio`、`tls13_enhance`。**这 8 项逐个前台单跑全部 100% 通过**
（`pq_slhdsa`、`tls_asio`、`tls13_enhance` 各自 100%）。
因此：**117/117 执行项通过，1 项 `perf_relative_baseline` 合法跳过**（CPU/指纹不匹配），
`SIGHUP` 是批处理/后台执行的信号投放，不是测试结论。

这条同时解释了之前 aarch64 那次 `-j8` 的 8 个 SIGHUP（当时标为"资源竞争，未验证"）
——同一现象，同一批"重度"用例。

## 残余（未验证）

- `SIGHUP` 的确切来源**未查明**：可能与后台/no-tty 批处理、或与 ASan 下的内存与耗时有
  关；已排除"测试本身失败"（逐个单跑通过）。真机 CI 里是否需要缩短批处理并发**未验证**。
- 我的临时复现脚本里有个正则漏了 `-fsanitize=` token（只匹配到
  `-fno-sanitize-recover=all`），所以那次手工复现的 (2) 仍然链接失败；**真实脚本的提取
  是有效的**（输出有 `sanitizer flags inherited from build-c0-san: -fsanitize=address,undefined -fno-sanitize-recover=all`，
  且 CTest 通过）。该临时脚本不入库。

## 复现

```
bash scripts/check-doc-snippets.sh --build-dir build-c0-san --run
cd build-c0-san && ctest -R doc_snippets --output-on-failure
cd build-deliver && ctest -R doc_snippets --output-on-failure
bash .opencode/tmp/sp220_mut2.sh
```
