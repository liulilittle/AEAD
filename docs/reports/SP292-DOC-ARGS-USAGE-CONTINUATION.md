# SP292 — `check-doc-args.py` 的 Usage 续行盲区与 `oracle-diff.sh` 真实缺陷

## 背景

SP291 收尾候选：`check-doc-args.py` 的 `usage_declared_args()` 覆盖 +
`check-doc-values.py` 的枚举解析边界。

## 一、排查结论

- **`check-doc-args.py`**：`usage_declared_args()` 只读 **Usage 首行** →
  **16 个脚本**的续行标志**从未被验证**（如 `build-wsl.sh` 的
  `--clean/--compiler/--jobs/--no-tests`、`qemu-matrix.sh` 的
  `--arm-build/--backends/--native-build/--timeout/--verbose`）；
- **`oracle-diff.sh`**：Usage 第 18 行声明 `--jobs 4`，但分发器**无
  `--jobs` 分支**（落入 `*)` 错误）→ **真实缺陷**（门禁修复后暴露）。

## 二、修法

1. **门禁**：`usage_declared_args()` 读**整个 Usage 块**（首行 + `#` 续行，
   空 `#` 行结束）。真树效果：`checked: 17 → 93`；
2. **脚本**：`oracle-diff.sh` 的 Usage 删除 `--jobs 4`（该标志未实现）。

真树 `RESULT: PASS -- all 93 documented argument(s) accepted`。

## 三、一处实现陷阱

初版续行检测要求 `line[:1] in (' ', '\t')`——但续行以 `#` 开头
（`#   scripts/...`）→ 门禁返回空。改为 `s.startswith('#') and s != '#'`
后正确。

## 四、自测与变异

自测（`.opencode/tmp/sp292_selftest.sh`）三项：真树 PASS（93 个）/
续行标志被接受 PASS / 续行标志被拒绝 FAIL。

| 变异 | 结果 |
|---|---|
| A：只读首行（旧盲区） | **KILLED** |
| 还原后 | selftest rc=0 |

## 五、C0

- `bash -n scripts/oracle-diff.sh` **rc=0**；
- `check-doc-args.py` 真树 PASS；17 个门禁全部 PASS。

## 六、未验证

- 未验证 `--jobs` 是否应实现（脚本顺序执行，无并行需求；从 Usage 删除
  而非实现，因无 `JOBS` 变量与并行逻辑）；
- 未验证续行检测对**非 `#` 开头的续行**（真树全部为 `#` 注释块）。
