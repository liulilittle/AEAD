# SP342 — 扫描管道后 `$?`/`PIPESTATUS` 缺陷

## 背景

SP341 收尾候选——扫描管道后 `$?` 捕获（`| tee`/`| grep` 后 `$?` 是**最后一个**
命令的状态，非被测命令）。

## 一、排查结论

- **扫描范围**：`scripts/**/*.sh` 中管道后 4 行内出现 `$?`/`PIPESTATUS` 的位置；
- **3 处命中，全部正确使用 `PIPESTATUS[0]`**：
  - `perf-floor-gate.sh:584-585`（`cmake --build | tee` → `return "${PIPESTATUS[0]}"`）；
  - `perf-floor-gate.sh:728-729`（`ctest | tee` → `rc=${PIPESTATUS[0]}`）；
  - `qemu-cross-suite.sh:231-232`（`run | tee` → `RC=${PIPESTATUS[0]}`）；
- **`qemu-cross-suite.sh:235`**：`else` 分支无管道 → `RC=$?`（**正确**）；
- **结论**：**无缺陷**。

## 二、C0

构建零错误零警告；ctest rc=0。

## 三、未验证

- 未验证 `PIPESTATUS` 在**子 shell** 中的语义（`$(... | tee)` 命令替换）；
- 未验证 `set -o pipefail` 是否设置（3 处均显式用 `PIPESTATUS`，不依赖它）。
