# SP334 — 修复 `vectors_index.md` 的 `/tmp` 路径违规

## 背景

SP333 收尾候选——KAT 生成器审查发现 `vectors_index.md:32` 仍写
`/tmp/aead-docs/`（WSL 系统临时目录），违反 AGENTS.md 硬约束，且与
`gen-kats.py:27` 的默认路径 `.opencode/tmp/aead-docs` 不一致。

## 一、修复内容

- `tests/vectors/vectors_index.md:30-41`：
  - 正文改为 `$ROOT/.opencode/tmp/aead-docs/`（仓库内临时目录）；
  - 代码块 `mkdir -p /tmp/aead-docs && cd /tmp/aead-docs` 改为
    `mkdir -p "$ROOT/.opencode/tmp/aead-docs" && cd ...`。

## 二、验证

- **路径一致性**：`grep -rn "/tmp/aead-docs" tests/ scripts/` → 仅
  `.opencode/tmp/aead-docs` 引用（无 `/tmp` 违规）；
- **门禁**：18 个文档/代码门禁全部 PASS；
- **`check-doc-commands.py`**：rc=0（新命令路径被正确识别）；
- **C0**：构建零错误零警告。

## 三、未验证

- 未验证 `gen-kats.py` 的完整运行（依赖 `$AEAD_DOCS` 文档，需网络抓取）；
- 未验证 KAT 向量与生成器的字节一致性（文档缺失）。
