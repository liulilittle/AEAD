# SP263 — 文档内联枚举定义与头文件一致性

## 背景

SP262 收尾候选：审计文档内联的**枚举定义**（此前查了宏值、函数签名、结构体）。

## 一、清点

- 头文件 `typedef enum`：**27** 个；文档内联：**3** 个，**0 个名字缺失**。
- 3 个：`aead_rsa_format`（pubkey）、`aead_tls_hs_event`（handshake）、
  `aead_tls_hs_state`（handshake）。
- **初版 2 处"不匹配"**：都在 `docs/superpowers/specs/` 的**设计文档**里
  （一个省略了显式值、一个用 `...` 缩写），**非 API 文档**。

## 二、字段/成员比对：0 真实漂移

- 文档内联的 3 个枚举与头文件**成员名、显式值全部一致**。
- **en/zh 一处刻意不对称**：`aead_tls_handshake.zh.md` **故意省略**
  `aead_tls_hs_state`（"状态取值见头文件"），SP248 门禁已用
  `WHITELIST['docs/api/aead_tls_handshake'] = {1}` 记录同一事实。
  本门禁用 `DEFERRED` 表对齐同一约定。

## 三、新门禁

`scripts/check-doc-enums.py` 四项检查：
1. **名字存在性**——枚举名必须在头文件中；
2. **成员名集合一致**（**顺序不敏感**——枚举成员是集合，文档可换序）；
3. **成员值一致**——**显式值与隐式值等价解析**（`AEAD_DEMO_A` 隐式为 0，
   与头文件 `= 0` 等价）；
4. **en/zh 对称**（`DEFERRED` 表豁免刻意省略的枚举）。

结果：**`RESULT: PASS -- 3 enum declaration(s) match the headers, en/zh identical`**。

## 四、两处门禁设计要点

1. **顺序不敏感**：枚举成员是集合，文档换序是合法排版。若按顺序比对会
   误报。
2. **隐式值解析**：`AEAD_DEMO_A, AEAD_DEMO_B = 5` 中 `A` 隐式为 0——
   必须解析隐式值再比对，否则 `None != 0` 误报。

## 五、自测与变异

自测（`.opencode/tmp/sp263_selftest.py`）**八个用例各自断言精确失败计数**：

| 用例 | 期望 |
|---|---|
| 1 匹配 | rc=0 |
| 2 **成员换序** | rc=0（顺序不敏感） |
| 3 **隐式值等价** | rc=0 |
| 4 缺成员 | name=2，value=0 |
| 5 多成员 | name=2 |
| 6 值错 | name=0，value=2，且点名成员 |
| 7 名字不存在 | missing=2 |
| 8 en/zh 不对称 | asym=1 |

| 变异 | 结果 |
|---|---|
| A：禁用成员名比对 | **KILLED**（用例 4/5） |
| B：禁用成员值比对 | **KILLED**（用例 6） |
| C：禁用名字存在性 | **KILLED**（用例 7，`assert_reported` 断言"门禁崩溃而非报告"） |
| D：禁用 en/zh 对称 | **KILLED**（用例 8） |
| E：禁用隐式值解析 | **KILLED**（用例 3） |
| 还原后 | selftest rc=0 |

**一处变异陷阱（D-542 同族）**：变异 C 让门禁在 `hdr[name]` 上抛
**KeyError 崩溃**，自测 rc≠0 但**不是断言失败**。加 `assert_reported`
守卫后，变异 C 以 **`gate crashed instead of reporting`** 断言失败被 KILLED，
崩溃不再冒充击杀。

## 六、C0

本轮**无 C 代码改动**（新增 Python 门禁），编译门不适用。
九个文档门禁全部 rc=0。

## 未验证

- 只覆盖 `typedef enum ... { ... } name;` 形式；匿名 `typedef enum` 未纳入
  （文档中未出现）；
- 值解析只支持**十进制字面量**，不支持表达式（如 `1 << 3`）或十六进制；
- 头文件 27 个枚举中只有 3 个在文档内联，其余 24 个**未在文档中出现**——
  这是"不适用"而非"遗漏"（文档只内联调用方需要直接使用的枚举）。
