# SP275 — `check-doc-args.py` 的三处盲区

## 背景

SP274 收尾候选：`check-doc-args.py` 的 `accepts_unknown` 路径（无 `case`
分发器 → 接受未验证）与 `Usage:` 声明未验证——与 D-571 同型（静默接受）。

## 一、三处盲区

| # | 盲区 | 探针结果 |
|---|---|---|
| 1 | 无 `case "$1"` 分发器 → 文档参数被**静默接受**（`NOTE ... accepted unverified`，rc=0） | 无分发器 + 文档 `--keep` → rc=0 PASS |
| 2 | `Usage:` 声明的参数**从未被验证** | `Usage: [--keep]` 但分发器拒绝 → rc=0 PASS |
| 3 | `case "${1:-}"` 形式不被识别（`\$\{?1(?::-[^"}]*)?\}?"` 的 `\}` 必需） | `check-cxx-matrix.sh` 的 `${1:-}` → 误报无分发器 |

**真实缺陷**：`check-cxx-matrix.sh` 的 `Usage:` 声明 `--keep` 但**从不解析**
（无 `$1` 读取，`OUT_DIR` 从不清空）——文档声明了不存在的参数。

## 二、修法

1. **盲区 1**：无分发器 → **FAIL**（不再静默接受），点名脚本与参数数。
2. **盲区 2**：新增 `usage_declared_args()` + Pass 1——遍历 `scripts/*.sh`，
   解析 `Usage:` 行声明的 `--flag`，逐个对照分发器；拒绝即 FAIL。
3. **盲区 3**：正则改为 `\$\{?1(?::-[^"}]*)?\}?"`（`\}` 可选），支持
   `"$1"` 与 `"${1:-}"` 两种形式；同时支持 `while [ $# -gt 0 ]; do case ...`
   循环分发器。
4. **真实缺陷**：`check-cxx-matrix.sh` 实现 `--keep`（保留 `OUT_DIR`）+
   默认清空 + 未知参数 `exit 2`。

## 三、自测与变异

自测（`.opencode/tmp/sp275_selftest.sh`）六项：真树 PASS / 无分发器 FAIL /
Usage 声明被拒 FAIL / `while` 循环分发器 PASS / `case "$1"` PASS /
`case "${1:-}"` PASS。

**一处自测缺陷（关键）**：初版自测**未覆盖 `${1:-}` 形式** → 变异 C
（`${1:-}` 不被识别）**SURVIVED**。补第 6 项后 **3/3 KILLED**。

| 变异 | 结果 |
|---|---|
| A：恢复无分发器静默接受 | **KILLED** |
| B：禁用 Usage 声明检查 | **KILLED** |
| C：`${1:-}` 形式不被识别 | **KILLED**（补自测第 6 项后） |
| 还原后 | selftest rc=0 |

## 四、C0

本轮**无 C 代码改动**（Python/shell 门禁），编译门不适用。
`check-doc-args.py` 真树 PASS（54 个参数）；17 个门禁全部 PASS；
`check-cxx-matrix.sh --bogus` rc=2、`--keep`/`plain` rc=0。

## 未验证

- `Usage:` 行的多行形式（`# Usage:` 后跟 `#   1. ...`）只读第一行——
  若参数声明在续行，会被漏掉（当前所有脚本的参数都在首行）；
- 未验证 `scripts/*.py` 的 Usage 声明（门禁只扫 `*.sh`）；
- `check-cxx-matrix.sh --keep` 的语义（保留输出）未端到端验证
  （只验证了 rc=0）。
