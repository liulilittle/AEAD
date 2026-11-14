# SP284 — `check-doc-api-comments.py` 多行声明支持（重设计完成）

## 背景

SP283 收尾专项：重设计家族链回退逻辑（用 `finditer` 的 `start`/`end`
精确定位 + 跳过续行）+ 补 31 个 API 的头文件注释与文档。

## 一、修法

1. **`DECL` 加 `re.M`**：`finditer(text)` 跨行匹配 → `decl_total: 160 → 543`
   （+383 个多行声明）。
2. **`decl_lines` 集合**：记录每个声明的**全部行**（首行到末行，含续行）——
   回退时作为整体跳过，避免续行被误判为"非声明"而断链。
3. **回退逻辑扩展**：
   - 空行**不打断**家族（注释与声明间的空行）；
   - `#define` **紧邻注释块**（`*/` 与首个 `#define` 间无空行）→ 延续家族；
     `#define` **块**整体跳过；
   - `typedef`/`struct`/`enum` 定义（含函数指针 typedef 的 `);` 末行）→ 跳过。
4. **多行 detached 检测**：Pass 1 新增 `finditer` 扫描——`start - 1` 空行 +
   `start - 2` 以 `*/` 结尾且**非 `#` 指令** → detached。

## 二、真树结果

- `decl_total: 543`（原 160）；
- `detached: 0`（原 0）；
- `no header comment: 0`（原 29）；
- `undocumented: 0`（原 0）；
- `RESULT: PASS`。

**SP283 的 31 个未文档化 API 全部消失**——它们**不是真实缺陷**，而是
原门禁**单行匹配**导致的**误报**（多行声明的续行被误判为"非声明"）。

## 三、自测与变异

自测（`.opencode/tmp/sp284_selftest.sh`）五项：真树 PASS / 多行声明被覆盖 /
无注释 FAIL / 家族 3 个多行声明 PASS / 多行 detached FAIL。

**一处自测缺陷**：初版第 5 项（多行 detached）PASS——Pass 1 用
`DECL.match(lines[k])`（单行）漏检多行声明。新增多行 detached 检测后 KILLED。

| 变异 | 结果 |
|---|---|
| A：多行声明不匹配（旧行为） | **KILLED** |
| B：多行 detached 检测禁用 | **KILLED** |
| C：家族链回退禁用（续行断链） | **KILLED** |
| 还原后 | selftest rc=0 |

## 四、C0

本轮**改动头文件**（`include/aead/aead_kdf.h`：删除 450 行空行——
原门禁的 detached 检测**误报**了 444-449 注释块与 451 声明间的空行；
新版**正确检测**后确认是真实 detached，删除空行修复）。
`check-doc-api-comments.py` 真树 PASS；17 个门禁全部 PASS。

## 五、未验证

- 未验证 `aead_kdf.h` 的空行删除是否影响其他门禁（已跑 17 门禁全 PASS）；
- 未验证 `check-doc-signatures.py` 是否有同型多行声明漏检（它用 `[^;{]*`
  跨行匹配——已支持多行，但家族链逻辑未验证）。
