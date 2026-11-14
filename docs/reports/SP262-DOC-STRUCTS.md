# SP262 — 文档内联结构体定义与头文件一致性

## 背景

SP261 收尾候选：审计文档内联的**结构体定义**（此前查了 `#define` 值与函数签名）。

## 一、清点

- 头文件 `typedef struct`：**57** 个；文档代码块内联：**18** 个，
  **0 个名字在头文件中缺失**。
- 18 个覆盖：`aead_alg_info`、`aead_aead_params`、`aead_buf`、`aead_cpu_info`、
  `aead_digest_ctx`、`aead_ed448_ctx`、`aead_key`、`aead_sha256_ctx`、
  `aead_siv_key`、`aead_sm3_batch_ctx`、`aead_stream_ctx`、`aead_tls_ext_list`、
  `aead_tls_ext_view`、`aead_tls_handshake`、`aead_tls_hs_keys`、
  `aead_tls_record_ctx`、`aead_tls_record_keys`、`aead_x509_verify_options`。

## 二、字段比对：0 真实漂移

- **初版 3 处"不匹配"全是文档注释**（`aead_alg_info` 的 `block_len`/`tag_len`、
  `aead_x509_verify_options` 的 `now`），**剥注释后 0 处**。
- en/zh **18/18 对称**（结构体块逐字段相同）。
- 结论：**文档内联结构体与头文件一致，无需修改文档**。

## 三、新门禁

`scripts/check-doc-structs.py` 三项检查：
1. **名字存在性**——文档内联的结构体名必须在头文件中；
2. **字段列表一致**（剥注释后逐字段比对）——这是**唯一有价值**的检查，
   只查名字的门禁是空的；
3. **en/zh 对称**——同一结构体的中英块必须逐字段相同。

结果：**`RESULT: PASS -- 18 struct declaration(s) match the headers, en/zh identical`**。

## 四、一个门禁陷阱：首轮"0 checked"

门禁初版只扫 `docs/api/`，而 `aead_key` 在 **`docs/PORTABILITY.md`**——
实跑报 **"0 checked" 且 PASS**（空集通过）。**修正**：改为 `os.walk(docs)`
递归扫描全部文档。
**教训**：与 SP260"空集通过"同族——**门禁必须报告 checked 数**，
0 时要么 FAIL 要么显式声明"不适用"，禁止 0/0 当作通过。

## 五、自测与变异

自测（`.opencode/tmp/sp262_selftest.py`）**五个用例各自断言唯一失败类型**：

| 用例 | 期望 |
|---|---|
| 1 匹配（注释剥离、en/zh 同） | rc=0，field=0，asym=0 |
| 2 缺字段 | field=2（en+zh），missing=0，asym=0 |
| 3 多字段 | field=2 |
| 4 名字不存在 | missing=2，field=0 |
| 5 en/zh 不对称 | asym=1，field=1 |

**自测缺陷修正（本轮关键）**：初版 zh 总是**滞后** en 半步，导致
field/name/asym 三个检查**从不在同一用例里独立触发**——**变异 A/B/C 首轮全部
SURVIVED**。改为**每用例断言精确的失败计数**后：

| 变异 | 结果 |
|---|---|
| A：禁用字段比对 | **KILLED**（用例 2/3 的 field 计数） |
| B：禁用 en/zh 对称 | **KILLED**（用例 5 的 asym 计数） |
| C：禁用名字存在性 | **KILLED**（用例 4 的 missing 计数） |
| D：禁用注释剥离 | **KILLED**（用例 1 的注释被当成字段） |
| 还原后 | selftest rc=0 |

**另一处修正**：变异 C 初轮以 **IndexError 崩溃**而非断言失败"杀死"自测——
在自测里加"计数行必须存在"守卫，使崩溃不再被误判为有效击杀。

## 六、C0

本轮**无 C 代码改动**（新增 Python 门禁 + 文档未改），编译门不适用。
八个文档门禁全部 rc=0。

## 未验证

- 只覆盖 `typedef struct ... { ... } name;` 形式；`struct name { ... };`
  与匿名 `typedef` 未纳入（文档中未出现该形式）；
- 字段比对是**文本级**（顺序敏感、无类型等价归一），与签名门禁的
  "参数名剥离"不同——结构体字段名是 API 的一部分，故顺序敏感是正确的。
