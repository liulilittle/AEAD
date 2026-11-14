# SP250 — 文档命令真实性门禁：README 与 docs/*.md 的脚本/目录/目标对照

## 背景

SP249 收尾候选：`docs/` 的 4 个无对照文档需要**其他判据**。
本轮选择"文档命令真实性"——文档里每条构建/测试命令必须指向真实存在的
脚本、目录或 CMake 目标。

## 一、清点

文档中出现的命令分三类：

| 类别 | 数量 | 示例 |
|---|---|---|
| `bash scripts/*.sh` | 4 个脚本 | `build-wsl.sh` / `check-cxx-matrix.sh` / `check-cxx-overhead.sh` / `check-doc-snippets.sh` |
| `ctest --test-dir <dir>` | 1 个目录 | `build/wsl-release-native` |
| `cmake --build ... --target <name>` | 16 个目标 | `bench_digest` / `test_digest_kat` / `test_tls_record` 等 |

**全部真实存在**：4 个脚本文件存在、ctest 目录存在、
16 个目标全部能在 `build/wsl-release-native/build.ninja` 中解析。

## 二、一次"看似漂移"的排查

`docs/*.md` 写 `bash scripts/build-wsl.sh release native`，
而脚本 `case` 语句的**字面量**看起来只有 `debug|native`——
初判"文档写了脚本不接受的 `release`"。
实际 `scripts/build-wsl.sh:55` 的 `debug|release)` 分支**接受 `release`**，
是我的一行式正则 `^\s*(release|...)` 只匹配行首独立单词而漏掉了
`case` 分支里的 `debug|release)`。
**结论：不是漂移，是探针缺陷。** 直接跑
`bash scripts/build-wsl.sh --help` 即确认用法行写明
`[debug|release] [native|aarch64]`。

## 三、门禁

新增 `scripts/check-doc-commands.py`：
- 剥掉整行注释（注释掉的命令不是文档指令）；
- 每条 `bash scripts/<name>.sh` → 文件必须存在；
- 每条 `--test-dir <dir>` → 目录必须存在；
- 每条 `--target <name>` → 必须在 `build/wsl-release-native/build.ninja`
  的输出中解析得到。

```
RESULT: PASS -- every documented script/test-dir/target exists
```

**探针缺陷修正**：`--target` 正则会跨行抓取 `cd /mnt/f/AEAD` 的 `.`，
产生假阳性 `--target .`；已显式跳过 `.`。

## 四、自测与变异

自测夹具（`.opencode/tmp/sp250_selftest.py`）：
真树 → rc=0；植入缺失脚本/目录/目标 → rc=1 且三处全部点名；
**注释掉的命令不点名**（关键断言）。

| 变异 | 结果 |
|---|---|
| A：禁用注释剥离 | **KILLED**：`commented-out command must be ignored` |
| B：跳过目标检查 | **KILLED**：`missing target must be named` |
| 还原后 | selftest rc=0 |

## 五、四个脚本的 `--help` 实跑

`build-wsl.sh` / `check-cxx-matrix.sh` / `check-cxx-overhead.sh` /
`check-doc-snippets.sh` 全部 `--help` rc=0，用法行与文档调用形式一致。

## 未验证

- 门禁只检查**存在性**，不检查参数形式是否被脚本接受
  （如 `build-wsl.sh release aarch64` 的 `aarch64` 是否真的可用需实跑）；
  本轮用 `--help` 人工确认了四个脚本的用法行，但未做成自动断言。
- `--target` 的存在性只对照 `build/wsl-release-native` 一棵树；
  若某目标只在交叉树（`build-deliver-aarch64` 等）存在，会误报。
- `docs/performance.md` 中 `bash .opencode/tmp/bench_ratio.sh` 未纳入门禁
  （`.opencode/tmp` 是临时目录，不属工程产物）。
