# SP332 — 孤儿门禁扫描

## 背景

SP331 修复 `check_kat_coverage.sh` 孤儿门禁后，扫描其他**未接入门禁集**的脚本。

## 一、排查结论

- **25 个孤儿脚本**（98 个 `scripts/` 脚本中，25 个未被任何脚本引用）；
- **7 个独立门禁全部可执行且 PASS**：
  - `check-text-encoding.py`（1194 文件，无 U+FFFD）；
  - `check-missing.sh`（缺失 API 数 0）；
  - `check-floor-model.py`（floor 全部匹配）；
  - `digest-ship-check.sh`（11 digest TUs，0 error/0 warning）；
  - `tls1011-interop.sh`（16/16 PASS）；
  - `tls12-psk-interop.sh`（4/4 PASS）；
  - `isa-kernel-census.py` / `isa-dead-kernel.py`（报告脚本，rc=0）。
- **结论**：**无代码缺陷**——但 7 个独立门禁**未接入门禁集**，其回归无人守护
  （与 SP330 的 `check_kat_coverage.sh` 同型）。

## 二、C0

构建零错误零警告；ctest rc=0。

## 三、未验证

- 未验证其余 18 个孤儿脚本（多为 selftest/生成器/辅助）；
- 未将 7 个独立门禁接入门禁集（须用户定方案：接入 `check-doc-gates.sh`
  或独立阶段）。
