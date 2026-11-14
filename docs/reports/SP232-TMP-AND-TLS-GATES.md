# SP232 — /tmp 残留清零 + 8 个 TLS 门禁端到端；两个门禁第 3 阶段是死分支

## A. `/tmp` 残留清零（SP227 漏网）

SP227 清了 9 个脚本，但扫描发现 6 个文件仍把临时目录写在 WSL `/tmp`：

| 文件 | 原写法 | 改法 |
|---|---|---|
| `scripts/perf-floor-gate.sh:92` | `mktemp -d "${TMPDIR:-/tmp}/perf-floor-gate.XXXXXX"` | `mkdir -p "$ROOT/.opencode/tmp"` + `mktemp -d "$ROOT/.opencode/tmp/perf-floor-gate.XXXXXX"` |
| `scripts/verify-s390x-gate.sh:84` | `mktemp -d "${TMPDIR:-/tmp}/aead-s390x-gate.XXXXXX"` | 同上，用 `${ROOT_DIR}` |
| `scripts/ed25519/ct_negative_control.sh:13` | `D=/tmp/aead-ed-leaky` | `D="$ROOT/.opencode/tmp/aead-ed-leaky"` |
| `scripts/ed25519/interop.sh:17` | `D=/tmp/aead-ed-interop` | 同上 |
| `scripts/ed25519/redgreen.sh:14` | `D=/tmp/aead-ed-redgreen` | 同上 |
| `scripts/gen-kats.py:23` | `DOCS = os.environ.get("AEAD_DOCS", "/tmp/aead-docs")` | `os.path.join(ROOT, ".opencode", "tmp", "aead-docs")` + 同步 docstring |

**验证**：`bash -n` 5/5 通过；`python3 -c ast.parse` 通过；`perf-floor-gate.sh --selftest`
**56/56 PASS**（`build/sp232-tmpfix-verify.log`）；`mktemp -d` 落 `.opencode/tmp` 实测 OK。
全仓库复扫：真实 `/tmp` 引用 **NONE**（只剩注释与 `qemu-cross-suite.sh` 的 `/tmp/nowhere`
负测字符串）。

## B. 8 个 TLS 门禁端到端（`build/sp232-tls-gates.log`）

| 门禁 | EXIT |
|---|---|
| `tls12-interop.sh` | 0 |
| `tls13-interop.sh` | 0 |
| `tls12-psk-interop.sh` | 0 |
| `tls12-resume-interop.sh` | 0 |
| `ssl3-interop.sh` | 0 |
| `test-tls-asio.sh` | 0 |
| `tls-legacy-gate.sh` | **1**（第 3 阶段死分支） |
| `sp5-tls-gate.sh` | **1**（第 3 阶段死分支） |

## C. D-481：第 3 阶段引用不存在的生成器

两个门禁的第 1、2 阶段全绿（legacy 15/15、sp5 12/12），第 3 阶段 `vector freshness` FAIL：

```
python3: can't open file '.../build/tls-legacy-fix/gen_legacy_oracle.py': No such file
python3: can't open file '.../build/sp5-tls/gen_oracle_vectors.py': No such file
```

缺失的三个生成器：`gen_legacy_oracle.py`、`gen_tls10_vectors.py`（legacy 门禁）、
`gen_oracle_vectors.py`（sp5 门禁）。全仓库 `grep -rln` 只在**两个门禁自身**、
`tests/api/CMakeLists.txt:53` 的注释、以及四个 baked 头文件里出现这些名字——
**生成器本体从未存在于仓库**，`.opencode/backups/` 的 1181 个备份里也没有。

## D. D-482：ed25519 探针默认构建目录指向文档目录

`scripts/ed25519/*.sh` 三处 `BUILD=${1:-$ROOT/build}`，而 `$ROOT/build` 是**文档目录**
（ACCEPTANCE.md、AUDIT-*.md），不是 CMake 构建树 ⇒ 链接期
`cannot find /mnt/f/AEAD/build/libaead.a`。改默认 `$ROOT/build-deliver` 后
`ct_negative_control.sh` **EXIT=0**，且负控真的抓到注入缺陷：
`rounds flagged: 5/5` + `[  FAILED  ] ed25519_sign_is_constant_time`（table leak 0/5，
与脚本预期一致）。

## 未验证

- `tls-legacy-gate.sh --no-vectors` 与 `sp5-tls-gate.sh --no-vectors` 的通过路径未跑。
- `verify-s390x-gate.sh` 未完整运行（它是全量变异门禁，耗时长）。
- `gen_tls10_vectors.py` 与 `gen_oracle_vectors.py` 的期望语义只从门禁调用点推断，
  未读生成器源码（不存在）。
